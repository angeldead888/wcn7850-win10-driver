/* M5c3 step 2 model test: SSID from the registry, packet filter, and the receive path of one frame
   (descriptor -> Ethernet II -> filter) as M5cFrame and M5cIndicate put it together. */
#include "../src/ndis_m5c.h"
#include "../src/rx_m5c.h"
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t Bc[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}, Mdns[6] = {1, 0, 0x5e, 0, 0, 0xfb};
static const uint8_t All[6] = {1, 0, 0x5e, 0, 0, 1}, Other[6] = {2, 0, 0, 0, 0, 7};

static unsigned Ssid(const uint16_t *text, size_t n, uint8_t *out) { return WcnSsidFromUtf16(text, n, out); }

static void TestSsid(void)
{
    static const uint16_t name[] = {'X', 'i', 'a', 'o', 'm', 'i', '_', '1', '1'};
    uint16_t text[40];
    uint8_t out[WcnSsidMax];
    CHECK(Ssid(name, 9, out) == 9 && !memcmp(out, "Xiaomi_11", 9));
    for (unsigned i = 9; i < sizeof(out); ++i) CHECK(!out[i]);
    CHECK(!Ssid(name, 0, out));
    /* length in bytes: 32 pass, 33 do not */
    for (unsigned n = 1; n <= 40; ++n) {
        for (unsigned i = 0; i < n; ++i) text[i] = 'a';
        CHECK(Ssid(text, n, out) == (n <= 32 ? n : 0));
    }
    for (unsigned i = 0; i < 17; ++i) text[i] = 0x0416;          /* two bytes each */
    CHECK(Ssid(text, 16, out) == 32 && out[0] == 0xD0 && out[1] == 0x96);
    CHECK(!Ssid(text, 17, out));
    for (unsigned i = 0; i < 11; ++i) text[i] = 0x20AC;          /* three bytes each */
    CHECK(Ssid(text, 10, out) == 30 && out[0] == 0xE2 && out[1] == 0x82 && out[2] == 0xAC);
    CHECK(!Ssid(text, 11, out));
    for (unsigned i = 0; i < 18; i += 2) { text[i] = 0xD83D; text[i + 1] = 0xDE00; } /* U+1F600 */
    CHECK(Ssid(text, 16, out) == 32 && out[0] == 0xF0 && out[1] == 0x9F && out[2] == 0x98 && out[3] == 0x80);
    CHECK(!Ssid(text, 18, out));
    CHECK(!Ssid(text, 15, out));                                  /* cut pair */
    text[0] = 'a'; text[1] = 0xDC00; CHECK(!Ssid(text, 2, out));  /* lone low */
    text[1] = 0xD800; text[2] = 'b'; CHECK(!Ssid(text, 3, out));  /* high without low */
    text[1] = 0; text[2] = 'b'; CHECK(!Ssid(text, 3, out));       /* embedded NUL */
    text[1] = 0x7F; CHECK(Ssid(text, 2, out) == 2);
    text[1] = 0x80; CHECK(Ssid(text, 2, out) == 3);
    text[1] = 0x7FF; CHECK(Ssid(text, 2, out) == 3);
    text[1] = 0x800; CHECK(Ssid(text, 2, out) == 4);
    text[1] = 0xFFFF; CHECK(Ssid(text, 2, out) == 4);
}

static void TestFilter(void)
{
    uint8_t list[32 * 6];
    memset(list, 0, sizeof(list));
    memcpy(list + 31 * 6, Mdns, 6);
    for (uint32_t f = 0; f < 16; ++f) {
        CHECK(WcnEthFilter(Bc, Sta, f, list, 32) == (f & 8 ? WcnEthBroadcast : WcnEthDrop));
        CHECK(WcnEthFilter(Sta, Sta, f, list, 32) == (f & 1 ? WcnEthUnicast : WcnEthDrop));
        CHECK(WcnEthFilter(Other, Sta, f, list, 32) == WcnEthDrop);
        CHECK(WcnEthFilter(Mdns, Sta, f, list, 32) == (f & 6 ? WcnEthMulticast : WcnEthDrop));
        CHECK(WcnEthFilter(Mdns, Sta, f, list, 31) == (f & 4 ? WcnEthMulticast : WcnEthDrop));
        CHECK(WcnEthFilter(All, Sta, f, list, 32) == (f & 4 ? WcnEthMulticast : WcnEthDrop));
        CHECK(WcnEthFilter(All, Sta, f, list, 0) == (f & 4 ? WcnEthMulticast : WcnEthDrop));
    }
}

static uint8_t Buf[2048];
static void P32(unsigned off, uint32_t v) { for (unsigned i = 0; i < 4; ++i) Buf[off + i] = (uint8_t)(v >> (8 * i)); }

/* One frame through the receive path; returns its class, WcnEthDrop when Windows would not see it. */
static int Path(const uint8_t *da, const uint8_t *sa, uint32_t filter)
{
    static const uint8_t llc[8] = {0xAA, 0xAA, 3, 0, 0, 0, 8, 6};
    uint8_t out[1514], *p = Buf + 400;
    WcnRxFrame f;
    size_t n = 0;
    memset(Buf, 0, sizeof(Buf));
    Buf[51] = 0x30;
    P32(80, 24 + 8 + 28); P32(84, 1u << 8); P32(132, 1u << 31); P32(196, 1);
    memcpy(Buf + 212, da, 6); memcpy(Buf + 218, Ap, 6); memcpy(Buf + 224, sa, 6);
    p[0] = 8; p[1] = 2;
    memcpy(p + 4, da, 6); memcpy(p + 10, Ap, 6); memcpy(p + 16, sa, 6);
    memcpy(p + 24, llc, 8);
    WcnRxDecode(Buf, sizeof(Buf), Ap, Sta, &f);
    if (WcnRxToEthernet(Buf, sizeof(Buf), &f, Sta, out, sizeof(out), &n) != WcnEthOk) return WcnEthDrop;
    CHECK(n == 42 && !memcmp(out, da, 6) && !memcmp(out + 6, sa, 6));
    return WcnEthFilter(out, Sta, filter, Mdns, 1);
}

int main(void)
{
    TestSsid();
    TestFilter();
    CHECK(Path(Sta, Ap, 0xF) == WcnEthUnicast);
    CHECK(Path(Bc, Other, 0xF) == WcnEthBroadcast);
    CHECK(Path(Mdns, Ap, 0x3) == WcnEthMulticast);
    CHECK(Path(All, Ap, 0x3) == WcnEthDrop);
    CHECK(Path(Bc, Sta, 0xF) == WcnEthDrop);      /* echo of our own broadcast */
    CHECK(Path(Mdns, Sta, 0xF) == WcnEthDrop);    /* echo of our own multicast */
    CHECK(Path(Other, Ap, 0xF) == WcnEthDrop);    /* another station */
    CHECK(Path(Sta, Ap, 0) == WcnEthDrop);        /* no packet filter yet */
    if (failed) return 1;
    puts("ndis: all checks passed");
    return 0;
}
