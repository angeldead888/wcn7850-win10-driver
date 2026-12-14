/* M5b model test: AUTH / ASSOC_REQ frames, MGMT_TX_SEND, PEER_ASSOC (before and after the association
   response), VDEV_UP bytes against hand-worked values, using the real "Xiaomi_11" beacon of 0.7.0.35,
   and decoding of the events and frames M5b waits for. Sizes: build/ref-layout-m5b-0.7.0.36.md. */
#include <stdio.h>
#include <string.h>
#include "../src/wmi_m5b.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static uint32_t R32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void W32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> 8 * i); }

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t HtCap[28] = {45, 26, 0xEF, 0x09, 0x13, 0xFF, 0xFF, [27] = 0x00, [26] = 0x01};
static const uint8_t HtOp[24] = {61, 22, 0x2C, 0x05};

/* the "Xiaomi_11" beacon of 0.7.0.35 (first 236 bytes as received) */
static const uint8_t RealBeacon[] = {
        0x80,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x02,0x00,0x00,0x00,0x00,0x02,0x02,0x00,0x00,0x00,
        0x00,0x02,0xA0,0xD8,0x02,0xE0,0x60,0x46,0x05,0x00,0x00,0x00,0x64,0x00,0x21,0x11,0x00,0x09,0x58,0x69,
        0x61,0x6F,0x6D,0x69,0x5F,0x31,0x31,0x01,0x08,0x8C,0x12,0x98,0x24,0xB0,0x48,0x60,0x6C,0x05,0x04,0x01,
        0x02,0x00,0x00,0x07,0x0C,0x52,0x55,0x04,0x24,0x08,0x17,0x64,0x0C,0x1E,0x95,0x05,0x1E,0x20,0x01,0x00,
        0x3B,0x06,0x80,0x53,0x54,0x7D,0x80,0x81,0x23,0x02,0x17,0x00,0x2D,0x1A,0xEF,0x09,0x13,0xFF,0xFF,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,
        0x3D,0x16,0x2C,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0xDD,0x18,0x00,0x50,0xF2,0x02,0x01,0x01,0x81,0x00,0x03,0xA4,0x00,0x00,0x27,0xA4,
        0x00,0x00,0x42,0x43,0x5E,0x00,0x62,0x32,0x2F,0x00,0xBF,0x0C,0xB2,0x79,0x81,0x33,0xFA,0xFF,0x62,0x03,
        0xFA,0xFF,0x62,0x23,0xC0,0x05,0x01,0x2A,0x00,0xFA,0xFF,0xC3,0x04,0x02,0x17,0x17,0x17,0x7F,0x08,0x05,
        0x00,0x00,0x00,0x00,0x00,0x00,0x40,0xDD,0x0F,0x8C,0xFD,0xF0,0x01,0x01,0x02,0x01,0x00,0x02,0x01,0x01,
        0x09,0x02,0x03,0x03,0xDD,0x0A,0x00,0x17,0xF2,0x06,0x01,0x01,0x03,0x01,0x00,0x00,
};
static const uint8_t WmmParam[26] = {0xDD, 0x18, 0x00, 0x50, 0xF2, 2, 1, 1, 0x81};

static size_t Beacon(uint8_t *f)
{
    static const uint8_t ies[] = {0, 9, 'X','i','a','o','m','i','_','1','1',
                                  1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C};
    memset(f, 0, 256);
    f[0] = 0x80;
    memset(f + 4, 0xFF, 6);
    memcpy(f + 10, Ap, 6);
    memcpy(f + 16, Ap, 6);
    f[32] = 100;
    f[34] = 0x21; f[35] = 0x11;
    memcpy(f + 36, ies, sizeof(ies));
    memcpy(f + 36 + sizeof(ies), HtCap, 28);
    memcpy(f + 64 + sizeof(ies), HtOp, 24);
    memcpy(f + 88 + sizeof(ies), WmmParam, sizeof(WmmParam));
    return 88 + sizeof(ies) + sizeof(WmmParam);
}

static size_t AssocResp(uint8_t *f, unsigned status, unsigned aid, int ht)
{
    static const uint8_t rates[] = {1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C};
    size_t n = 30;
    memset(f, 0, 256);
    f[0] = 0x10;
    memcpy(f + 4, Sta, 6);
    memcpy(f + 10, Ap, 6);
    memcpy(f + 16, Ap, 6);
    f[24] = 0x21; f[25] = 0x11;
    f[26] = (uint8_t)status;
    f[28] = (uint8_t)aid; f[29] = (uint8_t)(aid >> 8);
    memcpy(f + n, rates, sizeof(rates)); n += sizeof(rates);
    if (ht) { memcpy(f + n, HtCap, 28); n += 28; memcpy(f + n, HtOp, 24); n += 24; }
    return n;
}

int main(void)
{
    uint8_t f[256], a[256], b[512];
    size_t n;
    WcnBss bss;
    WcnM5aDecision d;
    WcnM5bPeer p;
    WcnM5bRx rx;

    n = Beacon(f);
    CHECK(WcnM5aParseBss(f, n, 5220, &bss) == WcnBssOk);
    WcnM5aDecide(&bss, &d);
    CHECK(d.mode == WcnMode11NaHt40);

    /* AUTH */
    {
        static const uint8_t ref[30] = {0xB0, 0, 0, 0, 0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00, 0x00,
            0x00, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0, 0, 0, 0, 1, 0, 0, 0};
        CHECK(WcnM5bAuthFrame(Ap, Sta, f, sizeof(f)) == 30 && !memcmp(f, ref, 30));
        CHECK(WcnM5bAuthFrame(Ap, Sta, f, 29) == 0);
        memset(b, 0xAA, sizeof(b));
        CHECK(WcnM5bMgmtSendBody(0, 0, 0x12345000, f, 30, b, sizeof(b)) == 76);
        CHECK(R32(b) == WcnWmiCmdMgmtTxSend && R32(b + 4) == ((uint32_t)WcnWmiTagMgmtTxSend << 16 | 32));
        CHECK(R32(b + 8) == 0 && R32(b + 12) == 0 && R32(b + 16) == 0 && R32(b + 20) == 0x12345000 && R32(b + 24) == 0);
        CHECK(R32(b + 28) == 30 && R32(b + 32) == 30 && R32(b + 36) == 0 && R32(b + 40) == 0x00110020);
        CHECK(!memcmp(b + 44, ref, 30) && b[74] == 0 && b[75] == 0);
        CHECK(WcnM5bMgmtSendBody(0, 0, 0, f, 30, b, sizeof(b)) == 0);
    }
    /* ASSOC_REQ (get_assoc_req): 28 + SSID 11 + rates 10 + QoS cap 3 + HT 28 + WMM 9 = 89 */
    {
        static const uint8_t tail[] = {0x01, 0x04, 100, 0, 0, 9, 'X','i','a','o','m','i','_','1','1',
            1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C, 46, 1, 0, 45, 26, 0x6E, 0x08, 3, 0xFF, 0xFF, 0};
        static const uint8_t wmm[9] = {0xDD, 7, 0, 0x50, 0xF2, 2, 0, 1, 0};
        CHECK(WcnM5bAssocFrame(&bss, &d, Sta, 2, f, sizeof(f)) == 89);
        CHECK(f[0] == 0 && f[1] == 0 && f[22] == 0x10 && f[23] == 0 && !memcmp(f + 4, Ap, 6) && !memcmp(f + 10, Sta, 6));
        CHECK(!memcmp(f + 24, tail, sizeof(tail)) && !memcmp(f + 80, wmm, 9));
        CHECK(WcnM5bMgmtSendBody(0, 1, 0x12345100, f, 89, b, sizeof(b)) == 108);
        CHECK(R32(b + 12) == 1 && R32(b + 28) == 89 && R32(b + 32) == 64 && R32(b + 40) == 0x00110040);
        CHECK(!memcmp(b + 44, f, 64));
        {
            WcnBss x;
            WcnM5aDecision dx;
            CHECK(WcnM5aParseBss(RealBeacon, sizeof(RealBeacon), 5220, &x) == WcnBssOk && x.has_wmm == 1);
            WcnM5aDecide(&x, &dx);
            CHECK(WcnM5bAssocFrame(&x, &dx, Sta, 2, f, sizeof(f)) == 89 && !memcmp(f + 24, tail, sizeof(tail)));
            x.has_wmm = 0;               /* no NODE_QOS: neither element */
            CHECK(WcnM5bAssocFrame(&x, &dx, Sta, 2, f, sizeof(f)) == 77 && f[49] == 45);
        }
    }
    /* PEER_ASSOC before the response: 11A, no HT, AID 0 */
    WcnM5bPeerBefore(&bss, &d, &p);
    n = WcnM5bPeerAssocBody(0, Ap, &p, 1, 2, b, sizeof(b));
    CHECK(n == 308);
    CHECK(R32(b) == WcnWmiCmdPeerAssoc && R32(b + 4) == ((uint32_t)WcnWmiTagPeerAssoc << 16 | 244));
    CHECK(R32(b + 8) == 0xa7b21d36 && R32(b + 12) == 0xddfc && R32(b + 16) == 0 && R32(b + 20) == 1 && R32(b + 24) == 0);
    CHECK(R32(b + 28) == 3 && R32(b + 32) == 0x1121 && R32(b + 36) == 1 && R32(b + 40) == 0 && R32(b + 44) == 0);
    CHECK(R32(b + 52) == 0 && R32(b + 56) == 1 && R32(b + 64) == WcnMode11A && R32(b + 76) == 8 && R32(b + 80) == 0);
    CHECK(R32(b + 252) == 0x00110008 && R32(b + 256) == 0x2418120C && R32(b + 260) == 0x6C604830);
    CHECK(R32(b + 264) == 0x00110000 && R32(b + 268) == ((uint32_t)WcnWmiTagVhtRates << 16 | 20));
    for (size_t i = 292; i < 308; i += 4) CHECK(R32(b + i) == 0x00120000);
    /* ... and after it: HT40, two streams, AID 1 */
    n = AssocResp(a, 0, 0xC001, 1);
    CHECK(WcnM5bPeerAfter(&bss, a, n, 2, &p) == 1);
    CHECK(p.aid == 1 && p.ht == 1 && p.phymode == WcnMode11NaHt40);
    n = WcnM5bPeerAssocBody(0, Ap, &p, 0, 2, b, sizeof(b));
    CHECK(n == 324);
    CHECK(R32(b + 20) == 0 && R32(b + 24) == 1 && R32(b + 28) == 0x1B003 && R32(b + 40) == 0x09EF);
    CHECK(R32(b + 44) == 65535 && R32(b + 48) == 2 && R32(b + 52) == 0x6F && R32(b + 56) == 2 && R32(b + 64) == 6);
    CHECK(R32(b + 76) == 8 && R32(b + 80) == 16 && R32(b + 264) == 0x00110010);
    CHECK(R32(b + 268) == 0x03020100 && R32(b + 280) == 0x0F0E0D0C);
    CHECK(WcnM5bPeerAssocBody(0, Ap, &p, 0, 2, b, 323) == 0);
    CHECK(WcnM5bSmpsValue(p.htcaps) == 0 && WcnM5bSmpsValue(0) == 1 && WcnM5bSmpsValue(4) == 2);
    /* a basic MCS we do not have (MCS 16) -> no HT */
    {
        WcnBss x = bss;
        x.htop[8] = 1;
        CHECK(WcnM5bPeerAfter(&x, a, AssocResp(a, 0, 1, 1), 2, &p) == 1 && !p.ht && p.phymode == WcnMode11A);
    }
    CHECK(WcnM5bPeerAfter(&bss, a, 30, 2, &p) == 0);
    /* VDEV_UP */
    CHECK(WcnM5bVdevUpBody(0, 1, Ap, b, sizeof(b)) == 40);
    {
        const uint32_t w[10] = {WcnWmiCmdVdevUp, (uint32_t)WcnWmiTagVdevUp << 16 | 32, 0, 1, 0xa7b21d36, 0xddfc, 0, 0, 0, 0};
        for (int i = 0; i < 10; ++i) CHECK(R32(b + 4 * i) == w[i]);
    }
    /* frames */
    n = AssocResp(a, 17, 0xC001, 0);
    WcnM5bClassify(a, n, Ap, Sta, &rx);
    CHECK(rx.kind == WcnM5bAssocResp && rx.status == 17 && rx.aid == 0xC001 && rx.capinfo == 0x1121);
    WcnM5bClassify(a, 29, Ap, Sta, &rx);
    CHECK(rx.kind == WcnM5bShort);
    WcnM5bClassify(a, n, Sta, Sta, &rx);
    CHECK(rx.kind == WcnM5bNotOurs);
    a[0] = 0xB0;
    memset(a + 24, 0, 6); a[26] = 2;
    WcnM5bClassify(a, 30, Ap, Sta, &rx);
    CHECK(rx.kind == WcnM5bAuthResp && rx.algo == 0 && rx.seq == 2 && rx.status == 0);
    a[0] = 0xC0; memset(a + 4, 0xFF, 6); a[24] = 7;
    WcnM5bClassify(a, 26, Ap, Sta, &rx);
    CHECK(rx.kind == WcnM5bDeauth && rx.reason == 7);
    a[0] = 0x80;
    WcnM5bClassify(a, 100, Ap, Sta, &rx);
    CHECK(rx.kind == WcnM5bNotOurs);
    /* events */
    {
        WcnMgmtTxCompl c;
        uint32_t vdev = 9;
        uint8_t mac[6];
        memset(b, 0, sizeof(b));
        W32(b, WcnWmiEvMgmtTxCompl);
        W32(b + 4, (uint32_t)WcnWmiTagMgmtTxCompl << 16 | 20);
        W32(b + 8, 1); W32(b + 12, 0); W32(b + 20, 7); W32(b + 24, (uint32_t)-50);
        CHECK(WcnM5bTxCompl(b, 28, &c) && c.desc_id == 1 && c.status == 0 && c.ppdu_id == 7 && (int32_t)c.ack_rssi == -50);
        CHECK(!WcnM5bTxCompl(b, 24, &c));
        W32(b, WcnWmiEvPeerAssocConf);
        W32(b + 4, (uint32_t)WcnWmiTagPeerAssocConf << 16 | 12);
        W32(b + 8, 0);
        memcpy(b + 12, Ap, 6);
        CHECK(WcnM5bAssocConf(b, 20, &vdev, mac) && vdev == 0 && !memcmp(mac, Ap, 6));
        CHECK(!WcnM5bAssocConf(b, 8, &vdev, mac));
    }
    CHECK(WcnM5bWaitFor(0) == WcnM5bWaitFrame && WcnM5bWaitFor(1) == WcnM5bWaitNone && WcnM5bWaitFor(2) == WcnM5bWaitConf &&
          WcnM5bWaitFor(3) == WcnM5bWaitFrame && WcnM5bWaitFor(4) == WcnM5bWaitConf && WcnM5bWaitFor(6) == WcnM5bWaitNone);
    /* ids and tags of ref-layout-m5b-0.7.0.36, typed here a second time */
    {
        static const int ids[][2] = {{WcnWmiCmdVdevUp, 0x5005}, {WcnWmiCmdPeerAssoc, 0x6005}, {WcnWmiCmdMgmtTxSend, 0x7008},
            {WcnWmiEvPeerAssocConf, 0x6006}, {WcnWmiEvMgmtTxCompl, 0x7006}, {WcnWmiTagVdevUp, 0x5C},
            {WcnWmiTagPeerAssoc, 0x65}, {WcnWmiTagVhtRates, 0x66}, {WcnWmiTagMgmtTxSend, 0x1A6},
            {WcnWmiTagMgmtTxCompl, 0x1A7}, {WcnWmiTagPeerAssocConf, 0x1B2}, {WcnVdevParamHemuMode, 0x8002}};
        for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) CHECK(ids[i][0] == ids[i][1]);
    }
    puts(failures ? "m5b: FAILED" : "m5b: all checks passed");
    return failures != 0;
}
