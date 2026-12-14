/* M4d1 model test: START_SCAN bytes against a hand-built reference (ref-layout-m4d-0.7.0.32),
   SCAN_EVENT / MGMT_RX decoding and rejection of malformed TLVs. */
#include <stdio.h>
#include <string.h>
#include "../src/wmi_m4d.h"
#include "../src/wmi_m4b.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static void W32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void TestStartScan(void)
{
    /* Reference: word list of the body (little-endian u32), independent of wmi_m4d.c. */
    static const uint32_t words[48] = {
        0x00003001,                         /* WMI cmd header: START_SCAN_CMDID */
        0x004D009C,                         /* TLV 0x4D, len 156 */
        0xA000, 1, 0, 1, 0x1F,              /* scan_id, req_id, vdev, priority LOW, notify */
        50, 150, 50, 500, 0, 0, 0,          /* dwell a/p, min/max rest, repeat, spacing, idle */
        20000, 5, 0x11, 0,                  /* max_scan_time, probe_delay, flags, burst */
        1, 1, 0, 0, 0,                      /* num_chan, num_bssid, num_ssids, ie_len, n_probes */
        0, 0, 0, 0,                         /* mac_addr, mac_mask */
        0, 0, 0, 0, 0, 0, 0, 0,             /* ie_bitmap[8] */
        0, 0, 0, 40, 30, 0,                 /* vendor oui, flags_ext, dwell 2g/6g a, 6g p, start offset */
        0x00100004, 2437,                   /* ARRAY_UINT32 channel list */
        0x00130000,                         /* ARRAY_FIXED_STRUCT ssids (none) */
        0x00130008, 0xFFFFFFFF, 0x0000FFFF, /* ARRAY_FIXED_STRUCT bssid ff:ff:ff:ff:ff:ff */
        0x00110000                          /* ARRAY_BYTE extra ie (none) */
    };
    /* M4d2: world list of SCAN_CHAN_LIST, written out by hand (2.4 GHz ch 1-11, 5 GHz 36-64, 149-165). */
    static const uint32_t world[24] = {2412, 2417, 2422, 2427, 2432, 2437, 2442, 2447, 2452, 2457, 2462,
                                       5180, 5200, 5220, 5240, 5260, 5280, 5300, 5320,
                                       5745, 5765, 5785, 5805, 5825};
    static uint8_t ref[284], out[512];
    const uint32_t one = 2437;
    uint32_t list[24], zero[2] = {2437, 0};
    size_t n;
    /* One channel (M4d1 regression). */
    for (unsigned i = 0; i < 48; ++i) W32(ref + i * 4, words[i]);
    memset(out, 0xCC, sizeof(out));
    n = WcnM4dStartScanBody(&one, 1, out, sizeof(out));
    CHECK(n == 192 && n == WcnStartScanFixedBytes + 4);
    CHECK(memcmp(out, ref, 192) == 0);
    CHECK(WcnM4dStartScanBody(&one, 1, out, 191) == 0);
    CHECK(WcnM4dStartScanBody(zero, 2, out, sizeof(out)) == 0);
    CHECK(WcnM4dStartScanBody(&one, 0, out, sizeof(out)) == 0);
    CHECK(WcnM4dStartScanBody(&one, WcnStartScanMaxChannels + 1, out, sizeof(out)) == 0);
    /* World: same command, num_chan 24, ARRAY_UINT32 of 96 bytes, then the same tail. */
    for (unsigned i = 0; i < 41; ++i) W32(ref + i * 4, words[i]);
    W32(ref + 18 * 4, 24);                               /* num_chan (body offset 72) */
    W32(ref + 41 * 4, 0x00100060);
    for (unsigned i = 0; i < 24; ++i) W32(ref + (42 + i) * 4, world[i]);
    for (unsigned i = 0; i < 5; ++i) W32(ref + (66 + i) * 4, words[43 + i]);
    for (unsigned i = 0; i < 24; ++i) list[i] = WcnWorldChannelMhz(i);
    CHECK(WcnWorldChannelMhz(24) == 0);
    CHECK(memcmp(list, world, sizeof(world)) == 0);
    memset(out, 0xCC, sizeof(out));
    n = WcnM4dStartScanBody(list, 24, out, sizeof(out));
    CHECK(n == 284);
    CHECK(memcmp(out, ref, 284) == 0);
    for (unsigned i = 0; i < 284; ++i)
        if (out[i] != ref[i]) { printf("  diff at %u: %02X != %02X\n", i, out[i], ref[i]); break; }
    CHECK(out[284] == 0xCC);
}

static size_t ScanEvent(uint8_t *b, uint32_t type, uint32_t reason, uint32_t freq)
{
    W32(b, WcnWmiEvScan);
    W32(b + 4, 0x24u << 16 | 28);
    W32(b + 8, type); W32(b + 12, reason); W32(b + 16, freq);
    W32(b + 20, 1); W32(b + 24, 0xA000); W32(b + 28, 0); W32(b + 32, 0x12345678);
    return 36;
}

static void TestScanEvent(void)
{
    uint8_t b[64];
    WcnScanEvent ev;
    size_t n = ScanEvent(b, WcnScanEvCompleted, 0, 2437);
    CHECK(WcnM4dScanEvent(b, n, &ev) == 1);
    CHECK(ev.event_type == 2 && ev.reason == 0 && ev.channel_freq == 2437 && ev.scan_req_id == 1 &&
          ev.scan_id == 0xA000 && ev.vdev_id == 0);
    CHECK(WcnM4dScanEvent(b, n - 1, &ev) == 0);          /* TLV longer than the event */
    W32(b + 4, 0x24u << 16 | 20);                        /* fields cut short */
    CHECK(WcnM4dScanEvent(b, 28, &ev) == 0);
}

/* MGMT_RX: header TLV + ARRAY_BYTE with a beacon from BSSID 02:00:00:00:00:04, SSID "LINK 2". */
static size_t MgmtRx(uint8_t *b, uint32_t buf_len_override)
{
    static const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x04};
    uint8_t frame[64] = {0};
    size_t flen = 0, pad;
    frame[0] = 0x80;                                     /* beacon */
    memset(frame + 4, 0xFF, 6);
    memcpy(frame + 10, bssid, 6);
    memcpy(frame + 16, bssid, 6);
    flen = 36;                                           /* + timestamp, interval, capability */
    frame[flen++] = 1; frame[flen++] = 1; frame[flen++] = 0x82;   /* rates first: SSID found by walk */
    frame[flen++] = 0; frame[flen++] = 6;
    memcpy(frame + flen, "LINK 2", 6); flen += 6;
    frame[flen++] = 3; frame[flen++] = 1; frame[flen++] = 6;
    memset(b, 0, 160);
    W32(b, WcnWmiEvMgmtRx);
    W32(b + 4, 0x2Cu << 16 | 68);
    W32(b + 8, 6); W32(b + 12, 42); W32(b + 16, 1000); W32(b + 20, 3);
    W32(b + 24, buf_len_override ? buf_len_override : (uint32_t)flen);
    W32(b + 52, (uint32_t)-54); W32(b + 68, 0); W32(b + 72, 2437);
    pad = (flen + 3) & ~(size_t)3;
    W32(b + 76, 0x11u << 16 | (uint32_t)pad);
    memcpy(b + 80, frame, flen);
    return 80 + pad;
}

static void TestMgmtRx(void)
{
    uint8_t b[160];
    WcnMgmtRx rx;
    size_t n = MgmtRx(b, 0);
    CHECK(WcnM4dMgmtRx(b, n, &rx) == 1);
    CHECK(rx.chan_freq == 2437 && rx.channel == 6 && rx.snr == 42 && rx.rssi == -54 && rx.buf_len == 50);
    CHECK(rx.fc == 0x0080 && rx.has_ssid && rx.ssid_len == 6 && memcmp(rx.ssid, "LINK 2", 6) == 0);
    CHECK(memcmp(rx.bssid, "\x84\xd8\x1b\x9e\x0d\x57", 6) == 0);
    CHECK(rx.frame == b + 80);
    n = MgmtRx(b, 200);                                  /* buf_len beyond ARRAY_BYTE */
    CHECK(WcnM4dMgmtRx(b, n, &rx) == 0);
    n = MgmtRx(b, 0);
    CHECK(WcnM4dMgmtRx(b, 80, &rx) == 0);                /* frame TLV missing */
    W32(b + 4, 0x2Cu << 16 | 64);                        /* header shorter than 68 */
    CHECK(WcnM4dMgmtRx(b, n, &rx) == 0);
    n = MgmtRx(b, 0);
    b[80 + 40] = 40;                                     /* SSID element past the frame end: no SSID */
    CHECK(WcnM4dMgmtRx(b, n, &rx) == 1 && !rx.has_ssid);
    /* 0.7.0.64 (CR13): a second SSID element that differs: no SSID, no candidate (0.7.0.63: the first one won) */
    n = MgmtRx(b, 0);
    b[80 + 47] = 0; b[80 + 48] = 1; b[80 + 49] = 'X';
    CHECK(WcnM4dMgmtRx(b, n, &rx) == 1 && !rx.has_ssid && rx.ssid_conflict);
    n = MgmtRx(b, 0);
    CHECK(WcnM4dMgmtRx(b, n, &rx) == 1 && rx.has_ssid && !rx.ssid_conflict);
}

int main(void)
{
    TestStartScan();
    TestScanEvent();
    TestMgmtRx();
    if (failures) { printf("m4d: %d FAIL\n", failures); return 1; }
    printf("m4d: PASS\n");
    return 0;
}
