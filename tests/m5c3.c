/* M5c3 model test: native wifi MSDU -> Ethernet II (ath12k/qwz undecap_nwifi header rule), echo filter. */
#include "../src/rx_m5c.h"
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t Bc[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}, Host[6] = {2, 0, 0, 0, 0, 7};
static uint8_t Buf[2048], Out[1600];
static WcnRxFrame F;
static size_t Len;

static void P32(unsigned off, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) Buf[off + i] = (uint8_t)(v >> (8 * i));
}

/* fc0/fc1: frame control of the decapped header; body: bytes after LLC/SNAP */
static uint8_t *Frame(unsigned pad, uint8_t fc0, uint8_t fc1, const uint8_t *da, const uint8_t *sa, unsigned body)
{
    static const uint8_t llc[8] = {0xAA, 0xAA, 3, 0, 0, 0, 8, 0};
    uint8_t fc[2], *p = Buf + 400 + pad;
    unsigned header;
    fc[0] = fc0; fc[1] = fc1;
    header = WcnRxHeaderBytes(fc);
    memset(Buf, 0, sizeof(Buf));
    Buf[51] = (uint8_t)(pad << 2 | 0x30);
    P32(80, header + 8 + body);
    P32(84, 1u << 8);
    P32(132, 1u << 31);
    P32(196, 1);
    memcpy(Buf + 212, da, 6); memcpy(Buf + 218, Ap, 6); memcpy(Buf + 224, sa, 6);
    p[0] = fc0; p[1] = fc1;
    memcpy(p + 4, da, 6); memcpy(p + 10, Ap, 6); memcpy(p + 16, sa, 6);
    memcpy(p + header, llc, 8);
    for (unsigned i = 0; i < body && 400 + pad + header + 8 + i < sizeof(Buf); ++i)
        p[header + 8 + i] = (uint8_t)(i * 7 + 1);
    return p;
}

static int Convert(size_t capacity)
{
    memset(Out, 0xEE, sizeof(Out));
    WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, &F);
    return WcnRxToEthernet(Buf, sizeof(Buf), &F, Sta, Out, capacity, &Len);
}

static int Good(const uint8_t *da, const uint8_t *sa, unsigned body)
{
    if (Len != 14u + body || memcmp(Out, da, 6) || memcmp(Out + 6, sa, 6) || Out[12] != 8 || Out[13]) return 0;
    for (unsigned i = 0; i < body; ++i) if (Out[14 + i] != (uint8_t)(i * 7 + 1)) return 0;
    for (size_t i = Len; i < sizeof(Out); ++i) if (Out[i] != 0xEE) return 0;
    return 1;
}

int main(void)
{
    uint8_t *p;
    /* ieee80211_hdrlen for every data frame control: 24, +6 addr4, +2 QoS, +4 HT control (QoS only) */
    for (unsigned a = 0; a < 256; ++a) for (unsigned b = 0; b < 256; ++b) {
        uint8_t fc[2];
        unsigned want = 24;
        fc[0] = (uint8_t)a; fc[1] = (uint8_t)b;
        if ((a & 0x0C) != 8) continue;
        if ((b & 3) == 3) want += 6;
        if (a & 0x80) { want += 2; if (b & 0x80) want += 4; }
        CHECK(WcnRxHeaderBytes(fc) == want);
    }
    /* every payload length, both l3 pads seen on this card */
    for (unsigned pad = 0; pad < 4; pad += 2) for (unsigned body = 0; body <= 1500; ++body) {
        Frame(pad, 0x08, 0x02, Sta, Host, body);
        CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Sta, Host, body));
    }
    /* what the card gives: 0x0208, group and unicast */
    Frame(0, 0x08, 0x02, Bc, Host, 28); CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Bc, Host, 28));
    /* QoS control kept by the card (qwz: has_qos, the header stays), with and without the order bit */
    Frame(0, 0x88, 0x02, Sta, Host, 100); CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Sta, Host, 100));
    Frame(0, 0x88, 0x82, Sta, Host, 100); CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Sta, Host, 100));
    /* the order bit without QoS adds nothing */
    Frame(0, 0x08, 0x82, Sta, Host, 100); CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Sta, Host, 100));
    /* retry and more-data bits do not matter */
    Frame(0, 0x08, 0x2a, Sta, Host, 100); CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Sta, Host, 100));
    /* echo: our own broadcast repeated by the AP; a frame of another station goes up */
    Frame(0, 0x08, 0x02, Bc, Sta, 328); CHECK(Convert(sizeof(Out)) == WcnEthEcho && !Len);
    /* header refused */
    Frame(0, 0x08, 0x03, Sta, Host, 64); WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, &F);
    CHECK(F.kind == WcnRxDataFromAp && WcnRxToEthernet(Buf, sizeof(Buf), &F, Sta, Out, sizeof(Out), &Len) == WcnEthHeaderBad);
    Frame(0, 0x08, 0x01, Ap, Host, 64); WcnRxDecode(Buf, sizeof(Buf), Ap, Ap, &F);
    CHECK(WcnRxToEthernet(Buf, sizeof(Buf), &F, Sta, Out, sizeof(Out), &Len) != WcnEthOk && !Len);
    Frame(0, 0x08, 0x42, Sta, Host, 64); CHECK(Convert(sizeof(Out)) == WcnEthProtected);
    /* LLC */
    p = Frame(0, 0x08, 0x02, Sta, Host, 64); p[29] = 0xF8; CHECK(Convert(sizeof(Out)) == WcnEthOk && Good(Sta, Host, 64));
    p = Frame(0, 0x08, 0x02, Sta, Host, 64); p[29] = 1; CHECK(Convert(sizeof(Out)) == WcnEthNoSnap);
    p = Frame(0, 0x08, 0x02, Sta, Host, 64); p[24] = 0x42; CHECK(Convert(sizeof(Out)) == WcnEthNoSnap);
    p = Frame(0, 0x08, 0x02, Sta, Host, 64); p[30] = 5; p[31] = 0xFF; CHECK(Convert(sizeof(Out)) == WcnEthNoSnap);
    p = Frame(0, 0x08, 0x02, Sta, Host, 64); p[30] = 6; p[31] = 0; CHECK(Convert(sizeof(Out)) == WcnEthOk && Out[12] == 6);
    /* length */
    Frame(0, 0x08, 0x02, Sta, Host, 1501); CHECK(Convert(sizeof(Out)) == WcnEthTooLong && !Len);
    Frame(0, 0x08, 0x02, Sta, Host, 100);
    CHECK(Convert(113) == WcnEthTooLong && Out[0] == 0xEE);
    CHECK(Convert(114) == WcnEthOk);
    Frame(0, 0x08, 0x02, Sta, Host, 64); P32(80, 31); CHECK(Convert(sizeof(Out)) == WcnEthNotData);
    Frame(0, 0x08, 0x02, Sta, Host, 64); P32(80, 1700); CHECK(Convert(sizeof(Out)) == WcnEthNotData);
    /* not native wifi, not from our AP, null, errors */
    Frame(0, 0x08, 0x02, Sta, Host, 64); P32(84, 0); CHECK(Convert(sizeof(Out)) == WcnEthNotData);
    Frame(0, 0x48, 0x02, Sta, Host, 64); CHECK(Convert(sizeof(Out)) == WcnEthNotData);
    Frame(0, 0x08, 0x02, Sta, Host, 64); P32(128, 1u << 31); CHECK(Convert(sizeof(Out)) == WcnEthNotData);
    /* a truncated buffer is never read past its end */
    Frame(0, 0x08, 0x02, Sta, Host, 64); WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, &F);
    CHECK(WcnRxToEthernet(Buf, 400 + 95, &F, Sta, Out, sizeof(Out), &Len) == WcnEthNotData);
    CHECK(WcnRxToEthernet(Buf, 400 + 96, &F, Sta, Out, sizeof(Out), &Len) == WcnEthOk);
    if (failed) return 1;
    puts("m5c3: all checks passed");
    return 0;
}
