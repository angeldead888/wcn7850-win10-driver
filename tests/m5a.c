/* M5a1 model test: beacon parse, channel mode and mgmt rate as qwz + net80211 (worked by hand from
   the notes in reference-notes.md, section M5a), VDEV_SET_PARAM / VDEV_START bytes against word lists
   (ref-layout-m5a1-0.7.0.34) and VDEV_START_RESP decoding. */
#include <stdio.h>
#include <string.h>
#include "../src/wmi_m5a.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static void W32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static const uint8_t Bssid[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};

/* Beacon: header, timestamp, interval 100, capability 0x0421, then the given IEs. */
static size_t Beacon(uint8_t *f, const uint8_t *ies, size_t ies_len)
{
    memset(f, 0, 36);
    f[0] = 0x80;
    memset(f + 4, 0xFF, 6);
    memcpy(f + 10, Bssid, 6);
    memcpy(f + 16, Bssid, 6);
    f[32] = 100; f[34] = 0x21; f[35] = 0x04;
    memcpy(f + 36, ies, ies_len);
    return 36 + ies_len;
}

static void HtIes(uint8_t *p, uint16_t htcaps, uint8_t mcs0, uint8_t primary, uint8_t htop0)
{
    memset(p, 0, 2 + 26 + 2 + 22);
    p[0] = 45; p[1] = 26; p[2] = (uint8_t)htcaps; p[3] = (uint8_t)(htcaps >> 8); p[5] = mcs0;
    p[28] = 61; p[29] = 22; p[30] = primary; p[31] = htop0;
}

static void TestHt20(void)
{
    static const uint8_t base[] = {0, 9, 'X', 'i', 'a', 'o', 'm', 'i', '_', '1', '1',
                                   1, 8, 0x82, 0x84, 0x8b, 0x96, 0x24, 0x30, 0x48, 0x6c,
                                   3, 1, 6, 42, 1, 0x04, 50, 4, 0x0c, 0x12, 0x18, 0x60};
    static const uint8_t neg[12] = {0x82, 0x84, 0x8b, 0x0c, 0x12, 0x96, 0x18, 0x24, 0x30, 0x48, 0x60, 0x6c};
    static const uint32_t words[38] = {
        0x00005003, 0x00580070, 0, 0, 100, 1, 8,       /* hdr, TLV, vdev, requestor, bcn int, dtim, LDPC */
        0, 0, 0, 0, 0, 0, 0, 0, 0,                     /* ssid (36 bytes) */
        0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 1, 0, 0, 0,      /* ... pref tx/rx 2, mbssid NON_MBSSID_AP */
        0x00500018, 2437, 2437, 0, 0x805, 0x00141400, 0x00001400,   /* wmi_channel */
        0x00120000                                     /* empty ARRAY_STRUCT (NoA) */
    };
    uint8_t ies[128], f[256], ref[152], out[200];
    WcnBss b;
    WcnM5aDecision d;
    size_t n;
    memcpy(ies, base, sizeof(base));
    HtIes(ies + sizeof(base), 0x01AC, 0xFF, 6, 0x00);
    n = Beacon(f, ies, sizeof(base) + 52);
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssOk);
    CHECK(b.chan == 6 && b.freq == 2437 && b.bintval == 100 && b.capinfo == 0x0421);
    CHECK(b.ssid_len == 9 && memcmp(b.ssid, "Xiaomi_11", 9) == 0 && memcmp(b.bssid, Bssid, 6) == 0);
    CHECK(b.nrates == 12 && b.has_htcap && b.has_htop && b.has_erp && b.erp == 0x04);
    WcnM5aDecide(&b, &d);
    CHECK(d.node_erp && d.abg_mode == WcnAbg11G && d.nrates == 12 && memcmp(d.rates, neg, 12) == 0);
    CHECK(d.min_basic == 2 && d.preamble == 1 && d.hw_rate_code == 0x10000103 && !d.cck_long_preamble);
    CHECK(d.supports_ht && d.allow_ht && !d.chan40 && d.sco == 0);
    CHECK(d.mode == WcnMode11NgHt20 && d.mhz == 2437 && d.freq1 == 2437 && d.info == 0x805 && !d.passive);
    CHECK(strcmp(WcnM5aModeName(d.mode), "11NG_HT20") == 0);
    for (unsigned i = 0; i < 38; ++i) W32(ref + i * 4, words[i]);
    CHECK(WcnM5aVdevStartBody(&d, 2, 2, 1, out, sizeof(out)) == 152 && memcmp(out, ref, 152) == 0);
    CHECK(WcnM5aVdevStartBody(&d, 2, 2, 1, out, 151) == 0);
    CHECK(WcnM5aStepBody(3, &d, &b, 2, 2, 1, out, sizeof(out)) == 152 && memcmp(out, ref, 152) == 0);
    /* VDEV_SET_PARAM: BEACON_INTERVAL = ni_intval, MGMT/BEACON rate = hw code */
    {
        static const uint32_t bi[5] = {0x5008, 0x005F000C, 0, 3, 100};
        static const uint32_t mr[5] = {0x5008, 0x005F000C, 0, 0x19, 0x10000103};
        static const uint32_t br[5] = {0x5008, 0x005F000C, 0, 0x5E, 0x10000103};
        uint8_t r[20];
        for (unsigned i = 0; i < 5; ++i) W32(r + i * 4, bi[i]);
        CHECK(WcnM5aStepBody(0, &d, &b, 2, 2, 1, out, sizeof(out)) == 20 && memcmp(out, r, 20) == 0);
        for (unsigned i = 0; i < 5; ++i) W32(r + i * 4, mr[i]);
        CHECK(WcnM5aStepBody(1, &d, &b, 2, 2, 1, out, sizeof(out)) == 20 && memcmp(out, r, 20) == 0);
        CHECK(WcnM5aStepBody(4, &d, &b, 2, 2, 1, out, sizeof(out)) == 20 && memcmp(out, r, 20) == 0);
        for (unsigned i = 0; i < 5; ++i) W32(r + i * 4, br[i]);
        CHECK(WcnM5aStepBody(2, &d, &b, 2, 2, 1, out, sizeof(out)) == 20 && memcmp(out, r, 20) == 0);
        CHECK(WcnM5aStepBody(5, &d, &b, 2, 2, 1, out, sizeof(out)) == 20 && memcmp(out, r, 20) == 0);
        CHECK(WcnM5aStepBody(6, &d, &b, 2, 2, 1, out, sizeof(out)) == 0);
    }
}

static void Mode(uint16_t htcaps, uint8_t mcs0, uint8_t primary, uint8_t htop0, uint32_t freq, uint8_t ds,
                 WcnM5aDecision *d)
{
    uint8_t ies[96], f[160];
    WcnBss b;
    size_t n;
    static const uint8_t g[] = {0, 1, 'x', 1, 8, 0x82, 0x84, 0x8b, 0x96, 0x24, 0x30, 0x48, 0x6c};
    memcpy(ies, g, sizeof(g));
    ies[sizeof(g)] = 3; ies[sizeof(g) + 1] = 1; ies[sizeof(g) + 2] = ds;
    HtIes(ies + sizeof(g) + 3, htcaps, mcs0, primary, htop0);
    n = Beacon(f, ies, sizeof(g) + 3 + 52);
    memset(d, 0xEE, sizeof(*d));
    CHECK(WcnM5aParseBss(f, n, freq, &b) == WcnBssOk);
    WcnM5aDecide(&b, d);
}

static void TestHtModes(void)
{
    WcnM5aDecision d;
    Mode(0x01AE, 0xFF, 6, 0x05, 2437, 6, &d);      /* SCA, CHW, CBW20_40, secondary 10 valid */
    CHECK(d.chan40 && d.sco == 1 && d.mode == WcnMode11NgHt40 && d.freq1 == 2447 && d.info == 0x807);
    Mode(0x01AE, 0xFF, 6, 0x07, 2437, 6, &d);      /* SCB, secondary 2 valid */
    CHECK(d.sco == 3 && d.mode == WcnMode11NgHt40 && d.freq1 == 2427);
    Mode(0x01AE, 0xFF, 3, 0x07, 2422, 3, &d);      /* SCB below channel 5: SCO cleared -> HT20 */
    CHECK(d.htop0 == 0x04 && d.sco == 0 && d.mode == WcnMode11NgHt20 && d.freq1 == 2422);
    Mode(0x01AC, 0xFF, 6, 0x05, 2437, 6, &d);      /* no CBW20_40 in HT caps -> HT20 */
    CHECK(!d.chan40 && d.mode == WcnMode11NgHt20 && d.freq1 == 2437);
    Mode(0x01AE, 0xFF, 6, 0x01, 2437, 6, &d);      /* SCA without CHW -> HT20 */
    CHECK(!d.chan40 && d.mode == WcnMode11NgHt20);
    Mode(0x01AE, 0x00, 6, 0x05, 2437, 6, &d);      /* rx MCS 0-7 empty: not HT -> 11G (ERP) */
    CHECK(!d.supports_ht && !d.allow_ht && d.mode == WcnMode11G && d.info == WcnMode11G);
    Mode(0x01AE, 0xFF, 44, 0x05, 5220, 44, &d);    /* 5 GHz HT40+: CCK dropped, basic 24 Mbit/s, OFDM */
    CHECK(d.mode == WcnMode11NaHt40 && d.freq1 == 5230 && d.preamble == 0 && d.abg_mode == WcnAbg11A);
    CHECK(d.nrates == 4 && d.min_basic == 48 && d.hw_rate_code == 0x10000001);
    Mode(0x01AC, 0xFF, 100, 0x00, 5500, 100, &d);  /* channel >= 52: PASSIVE */
    CHECK(d.passive && d.info == (WcnMode11NaHt20 | 0x800 | 0x80));
}

static void Legacy(const uint8_t *rates, unsigned n, const uint8_t *xr, unsigned nx, WcnM5aDecision *d)
{
    uint8_t ies[64], f[128];
    unsigned k = 0;
    WcnBss b;
    ies[k++] = 0; ies[k++] = 1; ies[k++] = 'y';
    ies[k++] = 1; ies[k++] = (uint8_t)n; memcpy(ies + k, rates, n); k += n;
    if (nx) { ies[k++] = 50; ies[k++] = (uint8_t)nx; memcpy(ies + k, xr, nx); k += nx; }
    ies[k++] = 3; ies[k++] = 1; ies[k++] = 1;
    CHECK(WcnM5aParseBss(f, Beacon(f, ies, k), 2412, &b) == WcnBssOk);
    WcnM5aDecide(&b, d);
}

static void TestRates(void)
{
    static const uint8_t b11[] = {0x82, 0x84, 0x0b, 0x16};
    static const uint8_t no1m[] = {0x84, 0x0b, 0x16, 0x0c, 0x12, 0x18, 0x24, 0x30};
    static const uint8_t ofdm[] = {0x8c, 0x12, 0x98, 0x24, 0xb0, 0x48, 0x60, 0x6c};
    static const uint8_t odd[] = {0x82, 0x84, 0x0b, 0x16, 0x2c};   /* 22 Mbit/s: not in 11g set */
    WcnM5aDecision d;
    Legacy(b11, 4, NULL, 0, &d);                    /* 11b AP: basic {1, 2} from setbasicrates */
    CHECK(!d.node_erp && d.abg_mode == WcnAbg11B && d.mode == WcnMode11B && d.nrates == 4);
    CHECK(d.rates[0] == 0x82 && d.rates[1] == 0x84 && d.rates[2] == 0x0b && d.rates[3] == 0x16);
    CHECK(d.min_basic == 2 && d.hw_rate_code == 0x10000103);
    Legacy(no1m, 8, NULL, 0, &d);                   /* no 1 Mbit/s: min basic 2 Mbit/s, long preamble */
    CHECK(d.node_erp && d.mode == WcnMode11G && d.min_basic == 4 && d.hw_rate_code == 0x10000102);
    CHECK(d.cck_long_preamble);
    Legacy(ofdm, 8, NULL, 0, &d);                   /* OFDM only on 2 GHz: no basic in 11g table -> 1 M */
    CHECK(d.node_erp && d.min_basic == 2 && d.hw_rate_code == 0x10000103 && !d.cck_long_preamble);
    CHECK(d.nrates == 8 && d.rates[0] == 0x0c && d.rates[7] == 0x6c);
    Legacy(odd, 5, NULL, 0, &d);                    /* DODEL removes 22 Mbit/s */
    CHECK(!d.node_erp && d.nrates == 4 && d.rates[3] == 0x16);
    {
        static const uint8_t many[8] = {0x82, 0x84, 0x8b, 0x96, 0x0c, 0x12, 0x18, 0x24};
        static const uint8_t x[10] = {0x30, 0x48, 0x60, 0x6c, 0x30, 0x48, 0x60, 0x6c, 0x30, 0x48};
        uint8_t ies[64], f[128];
        unsigned k = 0;
        WcnBss b;
        ies[k++] = 0; ies[k++] = 0;
        ies[k++] = 1; ies[k++] = 8; memcpy(ies + k, many, 8); k += 8;
        ies[k++] = 50; ies[k++] = 10; memcpy(ies + k, x, 10); k += 10;
        CHECK(WcnM5aParseBss(f, Beacon(f, ies, k), 2412, &b) == WcnBssOk);
        CHECK(b.nrates == 15 && b.ssid_len == 0);  /* setup_rates truncates to 15 */
    }
}

static void TestReject(void)
{
    uint8_t f[128];
    WcnBss b;
    static const uint8_t mismatch[] = {0, 1, 'z', 1, 1, 0x82, 3, 1, 1};
    static const uint8_t norates[] = {0, 1, 'z', 3, 1, 6};
    static const uint8_t nossid[] = {1, 1, 0x82, 3, 1, 6};
    static const uint8_t bigrates[] = {0, 1, 'z', 1, 16, 2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108, 2, 4, 11, 22};
    static const uint8_t htshort[] = {0, 1, 'z', 1, 1, 0x82, 3, 1, 6, 61, 21, 1};
    size_t n = Beacon(f, mismatch, sizeof(mismatch));
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssChanMismatch);
    CHECK(WcnM5aParseBss(f, n, 2412, &b) == WcnBssOk);
    n = Beacon(f, norates, sizeof(norates));
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssNoRates);
    n = Beacon(f, nossid, sizeof(nossid));
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssNoSsid);
    n = Beacon(f, bigrates, sizeof(bigrates));
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssNoRates);
    n = Beacon(f, htshort, sizeof(htshort) - 1);    /* HT op shorter than 22 is truncated -> loop stops */
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssOk && !b.has_htop);
    {
        /* 0.7.0.64 (CR13): two SSID elements that differ: no candidate (0.7.0.63: the last one won); the same twice: ok */
        static const uint8_t dupdiff[] = {0, 1, 'z', 1, 1, 0x82, 3, 1, 6, 0, 1, 'y'};
        static const uint8_t duplen[] = {0, 0, 1, 1, 0x82, 3, 1, 6, 0, 1, 'z'};
        static const uint8_t dupsame[] = {0, 1, 'z', 1, 1, 0x82, 3, 1, 6, 0, 1, 'z'};
        n = Beacon(f, dupdiff, sizeof(dupdiff));
        CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssSsidConflict);
        n = Beacon(f, duplen, sizeof(duplen));
        CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssSsidConflict);
        n = Beacon(f, dupsame, sizeof(dupsame));
        CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssOk && b.ssid_len == 1 && b.ssid[0] == 'z');
    }
    CHECK(WcnM5aParseBss(f, 30, 2437, &b) == WcnBssShort);
    f[0] = 0x40;                                    /* probe request */
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssNotBeacon);
    f[0] = 0x50;                                    /* probe response */
    CHECK(WcnM5aParseBss(f, n, 2437, &b) == WcnBssOk);
}

static void TestResp(void)
{
    uint8_t ev[64];
    WcnVdevStartResp r;
    memset(ev, 0, sizeof(ev));
    W32(ev, 0x5001);
    W32(ev + 4, 0x00280024);
    W32(ev + 8, 0); W32(ev + 12, 0); W32(ev + 16, 0); W32(ev + 20, 0); W32(ev + 24, 3);
    W32(ev + 28, 1); W32(ev + 32, 0); W32(ev + 36, 2); W32(ev + 40, 2);
    CHECK(WcnM5aVdevStartResp(ev, 44, &r) == 1);
    CHECK(r.status == 0 && r.chain_mask == 3 && r.smps_mode == 1 && r.cfgd_tx_streams == 2 && r.tlv_bytes == 36);
    CHECK(r.tail_offset == 44);
    CHECK(WcnM5aVdevStartResp(ev, 43, &r) == 0);    /* TLV longer than the event */
    W32(ev + 4, 0x00280038);                         /* 56-byte TLV as in the 0.7.0.34 run */
    W32(ev + 44, 0x13); W32(ev + 48, 0xFF);
    CHECK(WcnM5aVdevStartResp(ev, 64, &r) == 1);
    CHECK(r.tlv_bytes == 56 && r.tail_offset == 44 && r.cfgd_rx_streams == 2);
    W32(ev + 4, 0x00280020);
    CHECK(WcnM5aVdevStartResp(ev, 40, &r) == -1);   /* 32 bytes: shorter than the struct -> error */
    CHECK(r.tlv_bytes == 32);
    W32(ev + 4, 0x00290024);
    CHECK(WcnM5aVdevStartResp(ev, 44, &r) == 0);    /* other tag */
}

int main(void)
{
    TestHt20();
    TestHtModes();
    TestRates();
    TestReject();
    TestResp();
    if (failures) return 1;
    printf("m5a: all checks passed\n");
    return 0;
}
