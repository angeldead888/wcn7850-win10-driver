/* M6 step 3 model test: INSTALL_KEY command and answer, what is logged of them, receive rule of a WPA2 network. */
#include <stdio.h>
#include <string.h>
#include "../src/wmi_m6.h"
#include "../src/wmi_m5b.h"
#include "../src/rx_m5c.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x6e, 1, 2, 3, 4, 5}, Sta[6] = {0, 0x13, 0x74, 9, 8, 7}, Other[6] = {2, 2, 2, 2, 2, 2};
static const uint8_t Mdns[6] = {1, 0, 0x5e, 0, 0, 0xfb};
static const uint8_t Key[16] = {0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF};

static uint32_t Get(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int Contains(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        if (p[i] >= 0xA0 && p[i] <= 0xAF) return 1;
    return 0;
}

static void TestCommand(void)
{
    static const uint8_t rsc[8] = {1, 2, 3, 4, 5, 6, 0, 0};
    /* by words, from build/ref-layout-m6-step0.md: offset in the command = index * 4 */
    uint32_t want[26];
    uint8_t b[200];
    for (int group = 0; group < 2; ++group) {
        memset(b, 0xEE, sizeof(b));
        CHECK(WcnInstallKeyBody(0, Ap, group ? 2 : 0, group ? WcnWmiKeyGroup : WcnWmiKeyPairwise, group ? rsc : NULL,
                                Key, b, sizeof(b)) == 128);
        memset(want, 0, sizeof(want));
        want[0] = 0x00600064;            /* tag 0x60, 100 bytes */
        want[2] = Get(Ap); want[3] = Ap[4] | Ap[5] << 8;
        want[4] = group ? 2 : 0;         /* key_idx */
        want[5] = group;                 /* key_flags */
        want[6] = 4;                     /* AES_CCM */
        if (group) { want[7] = 0x04030201; want[8] = 0x0605; }   /* key_rsc_counter */
        want[21] = 16;                   /* key_len */
        CHECK(Get(b) == 0x5009);
        for (unsigned i = 0; i < 26; ++i) CHECK(Get(b + 4 + i * 4) == want[i]);
        CHECK(Get(b + 108) == 0x00110010 && !memcmp(b + 112, Key, 16) && b[128] == 0xEE);
        /* what is logged ends before the key TLV */
        CHECK(WcnWmiLoggedBytes(b, 128) == 108 && !Contains(b, WcnWmiLoggedBytes(b, 128)) && Contains(b, 128));
    }
    CHECK(!WcnInstallKeyBody(0, Ap, 0, WcnWmiKeyPairwise, NULL, Key, b, 127));
    CHECK(!WcnInstallKeyBody(0, Ap, 1, WcnWmiKeyPairwise, NULL, Key, b, 200));
    CHECK(!WcnInstallKeyBody(0, Ap, 0, WcnWmiKeyGroup, rsc, Key, b, 200));
    CHECK(!WcnInstallKeyBody(0, Ap, 4, WcnWmiKeyGroup, rsc, Key, b, 200));
    CHECK(!WcnInstallKeyBody(0, Ap, 1, 2, rsc, Key, b, 200));
    CHECK(!WcnInstallKeyBody(0, NULL, 1, 1, rsc, Key, b, 200) && !WcnInstallKeyBody(0, Ap, 1, 1, rsc, NULL, b, 200));
}

static void TestAnswer(void)
{
    uint8_t e[64] = {0x03, 0x50, 0, 0, 24, 0, 0x2A, 0};
    WcnInstallKeyDone d;
    memcpy(e + 12, Ap, 6);
    e[20] = 1; e[24] = 1; e[28] = 5;
    CHECK(WcnInstallKeyCompl(e, 32, &d) == 1 && d.vdev == 0 && !memcmp(d.mac, Ap, 6) && d.idx == 1 && d.flags == 1 && d.status == 5);
    for (size_t n = 0; n < 32; ++n) CHECK(!WcnInstallKeyCompl(e, n, &d));
    e[4] = 20; CHECK(!WcnInstallKeyCompl(e, 32, &d));
    e[4] = 24; e[6] = 0x2B; CHECK(!WcnInstallKeyCompl(e, 32, &d));
    CHECK(!WcnInstallKeyCompl(NULL, 32, &d));
    /* logged while keys are in the card: this answer whole, nothing of another event */
    CHECK(WcnKeyedLoggedBytes(e, 32) == 32);
    e[0] = 0x01; CHECK(WcnKeyedLoggedBytes(e, 64) == 8 && WcnKeyedLoggedBytes(e, 5) == 5 && WcnKeyedLoggedBytes(e, 0) == 0);
    e[0] = 0x09; CHECK(WcnKeyedLoggedBytes(e, 64) == 8);   /* the command itself, if it came back */
}

/* 0.7.0.64 (H1): only the answer to the INSTALL_KEY that was sent is taken, once (0.7.0.63 took any answer of vdev 0:
   another peer, index or type moved the key step on) */
static void TestKeyWait(void)
{
    WcnKeyWait w;
    WcnInstallKeyDone d;
    memset(&w, 0, sizeof(w));
    memset(&d, 0, sizeof(d));
    memcpy(d.mac, Ap, 6);
    CHECK(!WcnKeyWaitTake(&w, &d) && w.foreign == 1);                /* nothing sent */
    WcnKeyWaitArm(&w, 0, Ap, 0, WcnWmiKeyPairwise);
    d.idx = 1; CHECK(!WcnKeyWaitTake(&w, &d));                       /* another index */
    d.idx = 0; d.flags = WcnWmiKeyGroup; CHECK(!WcnKeyWaitTake(&w, &d));
    d.flags = WcnWmiKeyPairwise; d.vdev = 1; CHECK(!WcnKeyWaitTake(&w, &d));
    d.vdev = 0; memcpy(d.mac, Other, 6); CHECK(!WcnKeyWaitTake(&w, &d));
    CHECK(w.foreign == 5 && w.armed);
    memcpy(d.mac, Ap, 6); d.status = 7;                              /* the status is the caller's */
    CHECK(WcnKeyWaitTake(&w, &d) && !w.armed && !WcnKeyWaitTake(&w, &d) && w.foreign == 6);   /* once */
    WcnKeyWaitArm(&w, 0, Ap, 2, WcnWmiKeyGroup);
    d.idx = 2; d.flags = WcnWmiKeyGroup; CHECK(WcnKeyWaitTake(&w, &d) && w.foreign == 6);
}

/* 0.7.0.64 (H1): one whitelist for every raw receive in ETW (0.7.0.63: SERVICE_AVAILABLE went out with 512 bytes also
   after an INSTALL_KEY) */
static void TestRaw(void)
{
    static uint8_t e[600];
    e[0] = 0x19; e[1] = 0x40;                                         /* some event, not INSTALL_KEY_COMPL */
    CHECK(WcnRawLoggedBytes(0, 1, e, 600, 512) == 512 && WcnRawLoggedBytes(0, 1, e, 100, 512) == 100);
    CHECK(WcnRawLoggedBytes(1, 1, e, 600, 512) == WcnKeyedRawBytes && WcnRawLoggedBytes(1, 0, e, 600, 16) == WcnKeyedRawBytes);
    CHECK(WcnRawLoggedBytes(1, 0, e, 5, 16) == 5 && WcnRawLoggedBytes(1, 1, e, 3, 64) == 3);
    e[0] = 0x03; e[1] = 0x50;                                         /* INSTALL_KEY_COMPL: whole, within cap */
    CHECK(WcnRawLoggedBytes(1, 1, e, 32, 64) == 32 && WcnRawLoggedBytes(1, 1, e, 600, 64) == 64);
    CHECK(WcnRawLoggedBytes(1, 0, e, 32, 64) == WcnKeyedRawBytes);   /* as HTT: no exception */
}

static uint8_t Buf[2048], Out[1514];
static WcnRxFrame F;
static size_t Len;
static int Llc;
static void P32(unsigned at, uint32_t v) { for (unsigned i = 0; i < 4; ++i) Buf[at + i] = (uint8_t)(v >> (i * 8)); }

/* native wifi frame of the AP: fc, decrypt status, CCMP header or not, ethertype, body bytes */
static void Make(unsigned fc0, unsigned fc1, unsigned status, int ccmp, unsigned type, const uint8_t *da, unsigned body)
{
    uint8_t *p = Buf + WcnRxDescBytes, *q;
    unsigned header = fc0 & 0x80 ? 26 : 24;
    memset(Buf, 0, sizeof(Buf));
    p[0] = (uint8_t)fc0; p[1] = (uint8_t)fc1;
    memcpy(p + 4, da, 6); memcpy(p + 10, Ap, 6); memcpy(p + 16, Other, 6);
    q = p + header;
    if (ccmp) { static const uint8_t iv[8] = {7, 0, 0, 0x60, 0, 0, 0, 0}; memcpy(q, iv, 8); q += 8; }
    q[0] = q[1] = 0xAA; q[2] = 3; q[6] = (uint8_t)(type >> 8); q[7] = (uint8_t)type;
    for (unsigned i = 0; i < body; ++i) q[8 + i] = (uint8_t)(i * 7 + 1);
    Buf[WcnRxInfo5 + 1] = 0x30;
    P32(WcnRxInfo10, header + (ccmp ? 8u : 0u) + 8 + body);
    P32(WcnRxInfo11, 1u << 8);
    P32(WcnRxInfo14, 1u << 31 | status << 10);
    P32(WcnRxInfo4, 1);
    memcpy(Buf + WcnRxFrameCtl, p, 2);
    memcpy(Buf + WcnRxAddr1, da, 6); memcpy(Buf + WcnRxAddr2, Ap, 6);
}

static int Go(void)
{
    WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, &F);
    memset(Out, 0xEE, sizeof(Out));
    return WcnRxToEthernetRsn(Buf, sizeof(Buf), &F, Sta, Out, sizeof(Out), &Len, &Llc);
}

static int Good(const uint8_t *da, unsigned type, unsigned body, int llc)
{
    if (Len != 14 + body || Llc != llc || memcmp(Out, da, 6) || memcmp(Out + 6, Other, 6) ||
        Out[12] != type >> 8 || Out[13] != (type & 0xFF)) return 0;
    for (unsigned i = 0; i < body; ++i) if (Out[14 + i] != (uint8_t)(i * 7 + 1)) return 0;
    return 1;
}

static void TestReceive(void)
{
    /* decrypted: with and without the bit, with and without the CCMP header, unicast and group, plain and QoS */
    for (unsigned bit = 0; bit < 2; ++bit)
        for (int ccmp = 0; ccmp < 2; ++ccmp)
            for (unsigned qos = 0; qos < 2; ++qos)
                for (unsigned group = 0; group < 2; ++group) {
                    const uint8_t *da = group ? Mdns : Sta;
                    Make(qos ? 0x88 : 0x08, bit ? 0x42 : 0x02, 0, ccmp, 0x0800, da, 100);
                    CHECK(Go() == WcnEthOk && Good(da, 0x0800, 100, ccmp ? 8 : 0) && F.decrypt == 0);
                }
    /* an EAPOL frame: open or decrypted, never one that the card could not decrypt */
    Make(0x08, 0x02, 1, 0, 0x888E, Sta, 99); CHECK(Go() == WcnEthOk && Good(Sta, 0x888E, 99, 0) && F.decrypt == 1);
    Make(0x08, 0x42, 0, 0, 0x888E, Sta, 99); CHECK(Go() == WcnEthOk);
    Make(0x08, 0x42, 1, 0, 0x888E, Sta, 99); CHECK(Go() == WcnEthProtected && !Len && Llc == -1);
    /* open data in this network */
    Make(0x08, 0x02, 1, 0, 0x0800, Sta, 99); CHECK(Go() == WcnEthOpen && !Len);
    Make(0x08, 0x02, 1, 0, 0x0800, Mdns, 99); CHECK(Go() == WcnEthOpen);
    Make(0x08, 0x02, 1, 1, 0x888E, Sta, 99); CHECK(Go() == WcnEthOpen);   /* not looked for at 8 in an open frame */
    /* every status that is not 0 */
    for (unsigned s = 1; s < 8; ++s) {
        Make(0x08, 0x42, s, 0, 0x0800, Mdns, 99); CHECK(Go() == WcnEthProtected && F.decrypt == s && !Len);
        Make(0x08, 0x42, s, 1, 0x0800, Mdns, 99); CHECK(Go() == WcnEthProtected);
        Make(0x08, 0x02, s, 0, 0x0800, Mdns, 99); CHECK(Go() == WcnEthOpen);
    }
    /* decrypted, but not a format we know */
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 99); Buf[400 + 24] = 0x42; CHECK(Go() == WcnEthUnknown && !Len && Llc == -1);
    Make(0x08, 0x42, 0, 1, 0x0800, Mdns, 99); Buf[400 + 32] = 0x42; CHECK(Go() == WcnEthUnknown);
    Make(0x08, 0x42, 0, 0, 0x0100, Mdns, 99); CHECK(Go() == WcnEthUnknown);
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 99); P32(WcnRxInfo11, 0); CHECK(Go() == WcnEthUnknown);       /* raw decap */
    Make(0x08, 0x43, 0, 0, 0x0800, Mdns, 99); CHECK(Go() == WcnEthUnknown);                            /* 4 addresses */
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 99); P32(WcnRxInfo10, 30); CHECK(Go() != WcnEthOk && !Len);
    /* not read past the MSDU: LLC/SNAP at 8 needs 16 bytes after the header */
    Make(0x08, 0x42, 0, 1, 0x0800, Mdns, 0); P32(WcnRxInfo10, 24 + 15); CHECK(Go() == WcnEthUnknown && !Len);
    Make(0x08, 0x42, 0, 1, 0x0800, Mdns, 0); CHECK(Go() == WcnEthOk && Len == 14);
    /* our own group frame; errors of the descriptor; another AP */
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 99); memcpy(Buf + 400 + 16, Sta, 6); CHECK(Go() == WcnEthEcho && !Len);
    Make(0x08, 0x42, 2, 0, 0x0800, Mdns, 99); P32(WcnRxInfo13, 1u << 29); CHECK(Go() == WcnEthNotData && F.kind == WcnRxDescError && F.decrypt == 2);
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 99); memcpy(Buf + 400 + 10, Other, 6); memcpy(Buf + WcnRxAddr2, Other, 6);
    CHECK(Go() == WcnEthNotData && F.kind == WcnRxDataOther);
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 1501); CHECK(Go() == WcnEthTooLong && !Len);
    Make(0x08, 0x42, 0, 1, 0x0800, Mdns, 1500); CHECK(Go() == WcnEthOk && Len == 1514);
    /* the open network is as before */
    Make(0x08, 0x42, 0, 0, 0x0800, Mdns, 99); WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, &F);
    CHECK(WcnRxToEthernet(Buf, sizeof(Buf), &F, Sta, Out, sizeof(Out), &Len) == WcnEthProtected);
    /* what M6Protected writes of an encrypted frame: the header, then LLC/SNAP or the CCMP header */
    Make(0x88, 0x42, 0, 1, 0x0800, Mdns, 99); Go();
    CHECK(WcnRxLoggedBytes(Buf + F.offset, &F) == 26 + 8 && Buf[F.offset + 26] == 7);
}

int main(void)
{
    TestCommand();
    TestAnswer();
    TestKeyWait();
    TestRaw();
    TestReceive();
    if (failed) return 1;
    puts("m6key: all checks passed");
    return 0;
}
