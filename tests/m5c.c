/* M5c1 model test: REO destination entries, refill cookie lookup and hal_rx_desc_wcn7850 decoding.
   Offsets and bits: build/ref-layout-m5c1-0.7.0.38.md. */
#include "../src/rx_m5c.h"
#include "../src/htt_m4a.h"
#include "../src/wmi_m5a2.h"
#include "../src/wmi_m5b.h"
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t Bc[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}, Host[6] = {2, 0, 0, 0, 0, 7};
static uint8_t Buf[2048];

static void P32(unsigned off, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) Buf[off + i] = (uint8_t)(v >> (8 * i));
}

/* broadcast ARP from Host through the AP, native wifi decap, l3 pad 2 */
static void Frame(unsigned pad)
{
    static const uint8_t llc[8] = {0xAA, 0xAA, 3, 0, 0, 0, 8, 6};
    uint8_t *p = Buf + 400 + pad;
    memset(Buf, 0, sizeof(Buf));
    Buf[50] = 0; Buf[51] = (uint8_t)(pad << 2 | 0x30);  /* info5: l3 pad 11:10, first 12, last 13 */
    P32(80, 60);                                        /* info10: length */
    P32(84, 1u << 8);                                   /* info11: native wifi */
    P32(132, 1u << 31);                                 /* info14: msdu_done */
    P32(180, 5u << 15);                                 /* info2: tid */
    P32(196, 1u | 0x123u << 20);                        /* info4: fc valid, sequence number */
    Buf[194] = 2;
    Buf[208] = 0x08; Buf[209] = 0x02;
    memcpy(Buf + 212, Bc, 6); memcpy(Buf + 218, Ap, 6); memcpy(Buf + 224, Host, 6);
    p[0] = 0x08; p[1] = 0x02;
    memcpy(p + 4, Bc, 6); memcpy(p + 10, Ap, 6); memcpy(p + 16, Host, 6);
    memcpy(p + 24, llc, 8);
}

static int Kind(WcnRxFrame *f)
{
    WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, f);
    return f->kind;
}

int main(void)
{
    WcnRxFrame f;
    WcnReoEntry e;
    uint8_t ent[32] = {0}, b[64];
    /* cookie <-> posted buffer, all 4095 */
    for (unsigned i = 0; i < WcnRefillBuffers; ++i) CHECK(WcnRxBufferIndex(WcnRefillCookie(i)) == (int)i);
    CHECK(WcnRxBufferIndex(0) == -1 && WcnRxBufferIndex((256u << 9) - 1) == -1);
    CHECK(WcnRxBufferIndex((256u << 9) + 4095) == -1 && WcnRxBufferIndex(0xFFFFF) == -1);
    /* entry: the first 8 bytes as posted on the refill ring */
    CHECK(WcnRefillEntry(ent, 0x12345800, 777) == 8);
    ent[12] = 2; ent[16] = 3; ent[20] = 0x11; ent[24] = 0x22; ent[28] = 1 << 1;
    WcnReoDecode(ent, &e);
    CHECK(e.paddr == 0x12345800 && e.rbm == WcnRefillRbm && WcnRxBufferIndex(e.cookie) == 777);
    CHECK(e.peer_id == 2 && e.first && e.last && !e.continuation && e.va == 0x2200000011ull);
    CHECK(e.push_reason == WcnReoPushRouting && !e.link_desc && !e.error_code);
    ent[16] = 4; ent[28] = 1 | 7 << 3;
    WcnReoDecode(ent, &e);
    CHECK(e.continuation && !e.first && e.link_desc && !e.push_reason && e.error_code == 7);
    /* data from the AP, pad 0 and 2 */
    for (unsigned pad = 0; pad < 4; pad += 2) {
        Frame(pad);
        CHECK(Kind(&f) == WcnRxDataFromAp);
        CHECK(f.ethertype == 0x0806 && f.msdu_len == 60 && f.pad == pad && f.offset == 400 + pad);
        CHECK(!memcmp(f.dst, Bc, 6) && !memcmp(f.src, Host, 6) && !memcmp(f.addr2, Ap, 6));
        CHECK(f.seq == 0x123 && f.tid == 5 && f.sw_peer_id == 2 && f.fc_valid && f.first && f.last && !f.errors);
    }
    CHECK(f.mpdu_fc == 0x0208 && !f.qos_valid);
    /* M7-4: QoS data in mpdu_start (frame control 0x0288, info4 QOS_CTRL_VALID 0x80), header decapped to 0x0208 */
    Frame(0); Buf[208] = 0x88; P32(196, 1u | 0x80u | 0x123u << 20);
    CHECK(Kind(&f) == WcnRxDataFromAp && f.fc == 0x0208 && f.mpdu_fc == 0x0288 && f.qos_valid && f.seq == 0x123);
    Frame(2);                                               /* as the loop left it */
    Buf[402] ^= 0; Buf[400 + 2 + 1] = 0x00;                 /* not from DS */
    CHECK(Kind(&f) == WcnRxDataOther);
    Frame(0); Buf[400] = 0x88; memmove(Buf + 426, Buf + 424, 8);   /* QoS header kept */
    CHECK(Kind(&f) == WcnRxDataFromAp && f.ethertype == 0x0806);
    Frame(0); Buf[400] = 0x48; CHECK(Kind(&f) == WcnRxNull);
    Frame(0); Buf[400] = 0x80; CHECK(Kind(&f) == WcnRxNotData);
    Frame(0); Buf[424] = 0; CHECK(Kind(&f) == WcnRxDataFromAp && f.ethertype == 0);
    Frame(0); Buf[218] ^= 1; CHECK(Kind(&f) == WcnRxMismatch);
    Frame(0); Buf[218] ^= 1; Buf[410] ^= 1; CHECK(Kind(&f) == WcnRxDataOther);
    /* filters of qwz and errors */
    Frame(0); P32(196, 0); CHECK(Kind(&f) == WcnRxInternal);
    Frame(0); Buf[216] = 0x84; Buf[217] = 0xE1; CHECK(Kind(&f) == WcnRxInternal);
    Frame(0); memcpy(Buf + 212, Host, 6); CHECK(Kind(&f) == WcnRxForeign);
    Frame(0); memcpy(Buf + 212, Sta, 6); memcpy(Buf + 404, Sta, 6);
    CHECK(Kind(&f) == WcnRxDataFromAp && !memcmp(f.dst, Sta, 6));
    Frame(0); P32(132, 0); CHECK(Kind(&f) == WcnRxNotDone);
    Frame(0); P32(80, 1649); CHECK(Kind(&f) == WcnRxBadLength);
    Frame(0); P32(80, 1648); CHECK(Kind(&f) == WcnRxDataFromAp);
    Frame(0); P32(80, 23); CHECK(Kind(&f) == WcnRxBadLength);
    Frame(0); P32(80, 31); CHECK(Kind(&f) == WcnRxBadLength);
    /* 0.7.0.64 (H1): a 4-address frame shorter than its addr4 is not read past msdu_len (0.7.0.63 took the source
       from bytes 24..29 with msdu_len 24..29) */
    Frame(0); Buf[401] = 0x03; memset(Buf + 424, 0x5A, 6); P32(80, 29);
    CHECK(Kind(&f) == WcnRxBadLength && !memcmp(f.src, "\0\0\0\0\0\0", 6) && !memcmp(f.dst, "\0\0\0\0\0\0", 6));
    Frame(0); Buf[401] = 0x03; memset(Buf + 424, 0x5A, 6); P32(80, 38);
    Kind(&f); CHECK(f.src[0] == 0x5A && f.src[5] == 0x5A);
    Frame(0); P32(84, 2u << 8); CHECK(Kind(&f) == WcnRxBadDecap);
    Frame(0); P32(84, 0); CHECK(Kind(&f) == WcnRxDataFromAp);
    Frame(0); P32(128, 1u << 31 | 1u << 12 | 1u << 27);
    CHECK(Kind(&f) == WcnRxDescError && f.errors == (WcnRxErrFcs | WcnRxErrAmsdu | WcnRxErrMpduLen));
    WcnRxDecode(Buf, 399, Ap, Sta, &f); CHECK(f.kind == WcnRxBadLength);
    /* AUTHORIZE: PEER_SET_PARAM 0x3 = 1 */
    CHECK(WcnM5a2PeerSetParamBody(0, Ap, WcnPeerParamAuthorize, 1, b, sizeof(b)) == 28);
    {
        static const uint8_t ref[28] = {0x04, 0x60, 0, 0, 20, 0, 0x64, 0, 0, 0, 0, 0, 0x02, 0x00, 0x00, 0x00, 0x00, 0x02,
                                        0, 0, 3, 0, 0, 0, 1, 0, 0, 0};
        CHECK(!memcmp(b, ref, sizeof(ref)));
    }
    CHECK(WcnM5bStepAuthorize == 7 && WcnM5bSteps == 8 && !strcmp(WcnM5bStepName(7), "WMI PEER_SET_PARAM AUTHORIZE"));
    CHECK(WcnM5bWaitFor(WcnM5bStepAuthorize) == WcnM5bWaitNone);
    if (failed) return 1;
    puts("m5c: all checks passed");
    return 0;
}
