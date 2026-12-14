/* M6 step 1 model test: RSN element of the beacon, ASSOC_REQ and PEER_ASSOC of a WPA2 network against those of the
   open one, what an EAPOL frame says about itself, and what may get into a trace. */
#include <stdio.h>
#include <string.h>
#include "../src/rsn.h"
#include "../src/wmi_m5b.h"
#include "../src/rx_m5c.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t Head[] = {0, 9, 'X','i','a','o','m','i','_','1','1',
                               1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C};
static const uint8_t HtCap[28] = {45, 26, 0xEF, 0x09, 0x13, 0xFF, 0xFF, [26] = 0x01};
static const uint8_t HtOp[24] = {61, 22, 0x2C, 0x05};
static const uint8_t Wmm[26] = {0xDD, 0x18, 0x00, 0x50, 0xF2, 2, 1, 1, 0x81};
/* mixed WPA2/WPA3: AKM 2 and 8, MFPC */
static const uint8_t Mixed[] = {48, 24, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, 4, 2, 0, 0, 0x0F, 0xAC, 2,
                                0, 0x0F, 0xAC, 8, 0x80, 0};
static const uint8_t Own[22] = {48, 20, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, 2, 0, 0};

static size_t Add(uint8_t *f, size_t n, const uint8_t *ie, size_t bytes) { memcpy(f + n, ie, bytes); return n + bytes; }

static size_t Beacon(uint8_t *f, const uint8_t *rsn, size_t rsn_bytes)
{
    size_t n = 36;
    memset(f, 0, 600);
    f[0] = 0x80;
    memset(f + 4, 0xFF, 6);
    memcpy(f + 10, Ap, 6); memcpy(f + 16, Ap, 6);
    f[32] = 100; f[34] = rsn_bytes ? 0x31 : 0x21; f[35] = 0x11;
    n = Add(f, n, Head, sizeof(Head));
    n = Add(f, n, rsn, rsn_bytes);
    n = Add(f, n, HtCap, sizeof(HtCap));
    n = Add(f, n, HtOp, sizeof(HtOp));
    return Add(f, n, Wmm, sizeof(Wmm));
}

static size_t AssocResp(uint8_t *f)
{
    size_t n = 30;
    memset(f, 0, 256);
    f[0] = 0x10;
    memcpy(f + 4, Sta, 6); memcpy(f + 10, Ap, 6); memcpy(f + 16, Ap, 6);
    f[24] = 0x31; f[25] = 0x11; f[28] = 1; f[29] = 0xC0;
    n = Add(f, n, Head + 11, 10);
    n = Add(f, n, HtCap, sizeof(HtCap));
    return Add(f, n, HtOp, sizeof(HtOp));
}

static void TestAssoc(void)
{
    uint8_t f[600], open_f[256], rsn_f[256], resp[256], open_b[512], rsn_b[512];
    uint8_t big[257];
    WcnBss open, rsn;
    WcnM5aDecision d;
    WcnM5bPeer po, pr;
    size_t n, m;
    memset(&po, 0, sizeof(po));
    memset(&pr, 0, sizeof(pr));
    CHECK(WcnM5aParseBss(f, Beacon(f, NULL, 0), 5220, &open) == WcnBssOk);
    CHECK(open.rsn_bytes == 0 && WcnRsnCheck(open.rsn_ie, open.rsn_bytes) == WcnRsnNone);
    CHECK(WcnM5aParseBss(f, Beacon(f, Mixed, sizeof(Mixed)), 5220, &rsn) == WcnBssOk);
    CHECK(rsn.rsn_bytes == sizeof(Mixed) && !memcmp(rsn.rsn_ie, Mixed, sizeof(Mixed)));
    CHECK(WcnRsnCheck(rsn.rsn_ie, rsn.rsn_bytes) == WcnRsnOk && (rsn.capinfo & 0x10));
    /* an element cut off by the end of the frame is not taken */
    n = Beacon(f, Mixed, sizeof(Mixed));
    memcpy(f + n, Mixed, 10);
    f[n + 1] = 200;
    { WcnBss x; CHECK(WcnM5aParseBss(f, n + 10, 5220, &x) == WcnBssOk && x.rsn_bytes == sizeof(Mixed)); }
    /* the longest element fits */
    memset(big, 0x5A, sizeof(big)); big[0] = 48; big[1] = 255;
    { WcnBss x; CHECK(WcnM5aParseBss(f, Beacon(f, big, 257), 5220, &x) == WcnBssOk && x.rsn_bytes == 257 && x.has_wmm); }
    /* ASSOC_REQ: the open frame plus the privacy bit and our element after the rates */
    WcnM5aDecide(&rsn, &d);
    n = WcnM5bAssocFrame(&open, &d, Sta, 2, open_f, sizeof(open_f));
    m = WcnM5bAssocFrame(&rsn, &d, Sta, 2, rsn_f, sizeof(rsn_f));
    CHECK(n == 89 && m == 111);
    CHECK(open_f[24] == 0x01 && open_f[25] == 0x04 && rsn_f[24] == 0x11 && rsn_f[25] == 0x04);
    CHECK(!memcmp(rsn_f, open_f, 24) && !memcmp(rsn_f + 26, open_f + 26, 49 - 26));
    CHECK(!memcmp(rsn_f + 49, Own, 22) && !memcmp(rsn_f + 71, open_f + 49, 89 - 49));
    /* PEER_ASSOC, before and after the response: NEED_PTK_4_WAY instead of AUTH, nothing else */
    for (int after = 0; after < 2; ++after) {
        unsigned changed = 0;
        if (after) {
            size_t r = AssocResp(resp);
            CHECK(WcnM5bPeerAfter(&open, resp, r, 2, &po) && WcnM5bPeerAfter(&rsn, resp, r, 2, &pr));
            CHECK(pr.ht && pr.aid == 1);
        } else {
            WcnM5bPeerBefore(&open, &d, &po);
            WcnM5bPeerBefore(&rsn, &d, &pr);
            po.capinfo = pr.capinfo;
        }
        CHECK(!po.rsn && pr.rsn);
        n = WcnM5bPeerAssocBody(0, Ap, &po, !after, 2, open_b, sizeof(open_b));
        m = WcnM5bPeerAssocBody(0, Ap, &pr, !after, 2, rsn_b, sizeof(rsn_b));
        CHECK(n && n == m);
        for (size_t i = 0; i < n; ++i) changed += open_b[i] != rsn_b[i];
        CHECK(changed == 1 && (open_b[28] & 5) == 1 && (rsn_b[28] & 5) == 4 && (open_b[28] ^ rsn_b[28]) == 5);
    }
}

static void TestNames(void)
{
    CHECK(!strcmp(WcnRsnName(WcnRsnOk), "Ok") && !strcmp(WcnRsnName(WcnRsnNone), "NoRsn"));
    CHECK(!strcmp(WcnRsnName(WcnRsnNoPsk), "NoAkmPsk") && !strcmp(WcnRsnName(WcnRsnPmfRequired), "PmfRequired"));
    CHECK(!strcmp(WcnRsnName(-1), "?") && !strcmp(WcnRsnName(WcnRsnResults), "?"));
}

static void Key(uint8_t *k, unsigned info, unsigned data)
{
    memset(k, 0xAB, 200);
    k[0] = 2; k[1] = 3; k[2] = 0; k[3] = (uint8_t)(95 + data); k[4] = 2;
    k[5] = (uint8_t)(info >> 8); k[6] = (uint8_t)info; k[7] = 0; k[8] = 16;
    for (unsigned i = 0; i < 8; ++i) k[9 + i] = (uint8_t)(i + 1);
    k[97] = 0; k[98] = (uint8_t)data;
}

static void TestEapol(void)
{
    static const struct { unsigned info; int message; } t[] = {
        {0x008A, 1}, {0x010A, 2}, {0x13CA, 3}, {0x030A, 4}, {0x1382, 11}, {0x0302, 12}, {0x028A, 1},
        {0x0082, 0}, {0x0008, 0}, {0x0D0A, 0}, {0x048A, 0}};
    uint8_t k[200];
    WcnEapolInfo e;
    for (unsigned i = 0; i < sizeof(t) / sizeof(t[0]); ++i) {
        Key(k, t[i].info, 22);
        CHECK(WcnEapolDecode(k, 99 + 22, &e) == 1 && e.message == t[i].message && e.info == t[i].info);
        CHECK(e.replay == 0x0102030405060708ull && e.key_bytes == 16 && e.data_bytes == 22 && e.desc == 2);
        CHECK(e.version == 2 && e.type == 3 && e.body_bytes == 117);
    }
    Key(k, 0x008A, 0);
    CHECK(WcnEapolDecode(k, 100, &e) == 1 && e.message == 1);       /* padded */
    for (unsigned n = 0; n < 99; ++n) CHECK(!WcnEapolDecode(k, n, &e) && !e.message && !e.replay);
    k[3] = 94; CHECK(!WcnEapolDecode(k, 99, &e));
    k[3] = 96; CHECK(!WcnEapolDecode(k, 99, &e) && !e.message);
    Key(k, 0x008A, 0); k[1] = 0; CHECK(!WcnEapolDecode(k, 99, &e) && e.type == 0);
}

/* Nothing that is logged of a frame reaches the nonce of an EAPOL message. */
static void TestLogged(void)
{
    WcnRxFrame f;
    uint8_t h[2] = {0x08, 0x02}, body[200];
    memset(&f, 0, sizeof(f));
    f.decap = WcnRxDecapNativeWifi;
    CHECK(WcnRxLoggedBytes(h, &f) == 32);
    for (unsigned a = 0; a < 256; ++a)
        for (unsigned b = 0; b < 256; ++b) {
            unsigned real;
            h[0] = (uint8_t)a; h[1] = (uint8_t)b;
            real = WcnRxHeaderBytes(h) + 8 + 17;
            CHECK(WcnRxLoggedBytes(h, &f) < real && WcnRxLoggedBytes(h, &f) <= 44);
        }
    f.decap = WcnRxDecapEthernet;
    CHECK(WcnRxLoggedBytes(h, &f) == 14);
    f.decap = 3;
    CHECK(WcnRxLoggedBytes(h, &f) == 14);
    {
        volatile int tlv = WcnRxPktHdr;                             /* 272, ref-layout-m5c1 */
        CHECK(tlv == 272 && tlv + 128 == WcnRxDescBytes);
    }
    /* INSTALL_KEY: the command without the TLV of the key; every other body whole */
    memset(body, 0, sizeof(body));
    body[0] = 0x09; body[1] = 0x50;
    CHECK(WcnWmiLoggedBytes(body, 4 + 104 + 4 + 16) == 108);
    CHECK(WcnWmiLoggedBytes(body, 50) == 50 && WcnWmiLoggedBytes(body, 2) == 2);
    body[0] = 0x05; body[1] = 0x60;
    CHECK(WcnWmiLoggedBytes(body, 128) == 128);
}

int main(void)
{
    TestAssoc();
    TestNames();
    TestEapol();
    TestLogged();
    if (failed) return 1;
    puts("m6rsn: all checks passed");
    return 0;
}
