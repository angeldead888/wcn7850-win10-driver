/* M5c3 step 3 model test: Ethernet II -> native wifi (and back through the receive code), the TCL entry of a slot,
   slots and cookies, completions that are not ours. */
#include "../src/tx_m5c2.h"
#include "../src/tx_m5c3.h"
#include "../src/rx_m5c.h"
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t Host[6] = {2, 0, 0, 0, 0, 7};
static uint8_t Eth[1600], Out[2100], Buf[2048];

static void Frame(size_t n)
{
    memset(Eth, 0, sizeof(Eth));
    memcpy(Eth, Host, 6); memcpy(Eth + 6, Sta, 6);
    Eth[12] = 8; Eth[13] = 0;
    for (size_t i = 14; i < n; ++i) Eth[i] = (uint8_t)(i * 13 + 5);
}

static void P32(uint8_t *p, uint32_t v) { for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t R32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void TestFrame(void)
{
    static const uint8_t llc[8] = {0xAA, 0xAA, 3, 0, 0, 0, 8, 0};
    uint8_t back[1600];
    for (size_t n = 14; n <= 1514; ++n) {
        WcnRxFrame f;
        size_t m, length = 0;
        Frame(n);
        memset(Out, 0xEE, sizeof(Out));
        m = WcnEthToNwifi(Eth, n, Ap, Sta, Out, WcnTxSlotBytes);
        CHECK(m == n + 18 && m <= WcnTxSlotBytes);
        CHECK(Out[0] == 8 && Out[1] == 1 && !Out[2] && !Out[3] && !Out[22] && !Out[23]);
        CHECK(!memcmp(Out + 4, Ap, 6) && !memcmp(Out + 10, Sta, 6) && !memcmp(Out + 16, Host, 6));
        CHECK(!memcmp(Out + 24, llc, 8) && !memcmp(Out + 32, Eth + 14, n - 14));
        for (size_t i = m; i < sizeof(Out); ++i) CHECK(Out[i] == 0xEE);
        /* the AP sends it on to Host: from DS, addr1 DA, addr2 BSSID, addr3 SA; the receive code gives the same frame */
        memset(Buf, 0, sizeof(Buf));
        memcpy(Buf + 400, Out, m);
        Buf[401] = 2;
        memcpy(Buf + 404, Host, 6); memcpy(Buf + 410, Ap, 6); memcpy(Buf + 416, Sta, 6);
        Buf[51] = 0x30;
        P32(Buf + 80, (uint32_t)m); P32(Buf + 84, 1u << 8); P32(Buf + 132, 1u << 31); P32(Buf + 196, 1);
        memcpy(Buf + 212, Host, 6); memcpy(Buf + 218, Ap, 6);
        WcnRxDecode(Buf, sizeof(Buf), Ap, Host, &f);
        CHECK(WcnRxToEthernet(Buf, sizeof(Buf), &f, Host, back, sizeof(back), &length) == WcnEthOk);
        CHECK(length == n && !memcmp(back, Eth, n));
        /* and at us it is an echo */
        CHECK(WcnRxToEthernet(Buf, sizeof(Buf), &f, Sta, back, sizeof(back), &length) == WcnEthEcho);
    }
    Frame(100);
    CHECK(!WcnEthToNwifi(Eth, 13, Ap, Sta, Out, 2048) && !WcnEthToNwifi(Eth, 1515, Ap, Sta, Out, 2048));
    CHECK(!WcnEthToNwifi(Eth, 0, Ap, Sta, Out, 2048) && !WcnEthToNwifi(NULL, 100, Ap, Sta, Out, 2048));
    CHECK(WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 118) == 118);
    memset(Out, 0xEE, sizeof(Out));
    CHECK(!WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 117) && Out[0] == 0xEE);
    Eth[6] ^= 2; CHECK(!WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048)); Eth[6] ^= 2;   /* not our source */
    Eth[12] = 5; Eth[13] = 0xDC; CHECK(!WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048)); /* length, not an ethertype */
    Eth[12] = 6; Eth[13] = 0; CHECK(WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048) == 118);
    /* WPA2: only the Protected bit changes, the length stays (no room for the CCMP header); EAPOL is refused */
    Eth[12] = 8; Eth[13] = 0; CHECK(WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048) == 118);
    memcpy(Buf, Out, 118);
    CHECK(WcnTxProtect(Out) && Out[0] == 0x08 && Out[1] == 0x41);
    Out[1] = 0x01; CHECK(!memcmp(Buf, Out, 118));
    Eth[12] = 0x88; Eth[13] = 0x8E; CHECK(WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048) == 118 && !WcnTxProtect(Out) && Out[1] == 0x01);
    Eth[12] = 0x88; Eth[13] = 0x8F; CHECK(WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048) == 118 && WcnTxProtect(Out));
    Eth[12] = 8; Eth[13] = 0x8E; CHECK(WcnEthToNwifi(Eth, 100, Ap, Sta, Out, 2048) == 118 && WcnTxProtect(Out));
    /* the same header as the DISCOVER that the card has sent in 0.7.0.40 */
    {
        uint8_t d[512];
        size_t n = WcnDhcpDiscover(Ap, Sta, 1, d, sizeof(d));
        memset(Eth, 0xFF, 6); memcpy(Eth + 6, Sta, 6); Eth[12] = 8; Eth[13] = 0;
        memcpy(Eth + 14, d + 32, n - 32);
        CHECK(WcnEthToNwifi(Eth, n - 18, Ap, Sta, Out, 2048) == n && !memcmp(Out, d, n));
    }
}

static void TestEntry(void)
{
    const uint32_t base = 0x99A00000;
    uint8_t e[32], w[32];
    WcnTxStatus t;
    WcnTxQueue q;
    for (unsigned slot = 1; slot <= WcnTxSlots; ++slot) {
        uint64_t dma = (uint64_t)base + (slot - 1) * WcnTxSlotBytes;
        CHECK(WcnTclEntry(e, dma, 118, slot, 11, 0xA) == 32);
        CHECK(R32(e) == (uint32_t)dma && R32(e + 4) == (0x500u | slot << 14) && R32(e + 16) == 118);
        /* the card gives the first two words back in the completion */
        memset(w, 0, 32);
        memcpy(w, e, 8);
        w[8] = 3;
        WcnTxComplete(w, &t);
        CHECK(t.ok && t.cookie == slot << 2 && t.paddr == dma);
        WcnTxQueueInit(&q);
        for (unsigned i = 1; i <= slot; ++i) { CHECK(WcnTxTake(&q) == i); WcnTxPut(&q, i, 118, 100, 1); }
        while (WcnTxNext(&q, 5)) { }
        CHECK(WcnTxDone(&q, t.cookie, t.paddr, base) == slot);
        CHECK(!WcnTxDone(&q, t.cookie, t.paddr, base));          /* twice */
    }
    /* the raw completion of 0.7.0.41: DMA 0x99CFB000, cookie 0, no longer ours */
    {
        static const uint8_t raw[32] = {0x00, 0xB0, 0xCF, 0x99, 0, 5, 0, 0, 0x0B, 0, 0, 0x19, 6, 0, 0x81, 0, 6, 0, 0xDF, 2};
        WcnTxComplete(raw, &t);
        CHECK(t.paddr == 0x99CFB000 && t.cookie == 0 && t.source == 3);
        CHECK(!WcnTxDone(&q, t.cookie, t.paddr, base));
    }
    memset(w, 0, 32); w[4] = 1; WcnTxComplete(w, &t); CHECK(t.paddr == 0x100000000ull);
}

static void TestSlots(void)
{
    const uint32_t base = 0x99A00000;
    WcnTxQueue q;
    unsigned slot;
    WcnTxQueueInit(&q);
    CHECK(!WcnTxNext(&q, 0) && !WcnTxOldest(&q));
    for (unsigned i = 1; i <= WcnTxSlots; ++i) CHECK(WcnTxTake(&q) == i);
    CHECK(!WcnTxTake(&q));
    CHECK(!WcnTxDone(&q, 1 << 2, base, base));                   /* taken, not in flight */
    WcnTxGiveBack(&q, 7);
    WcnTxGiveBack(&q, 7);                                        /* only once */
    CHECK(q.free_count == 1 && WcnTxTake(&q) == 7 && !WcnTxTake(&q));
    WcnTxPut(&q, 3, 60, 42, 1); WcnTxPut(&q, 1, 70, 52, 2);
    WcnTxPut(&q, 3, 60, 42, 1);                                  /* already pending */
    WcnTxPut(&q, 0, 1, 1, 1); WcnTxPut(&q, WcnTxSlots + 1, 1, 1, 1); WcnTxGiveBack(&q, 0); WcnTxGiveBack(&q, WcnTxSlots + 1);
    CHECK(q.pending_count == 2);
    CHECK(!WcnTxDone(&q, 3 << 2, base + 2 * 2048, base));        /* pending */
    CHECK(WcnTxNext(&q, 100) == 3 && WcnTxNext(&q, 200) == 1 && !WcnTxNext(&q, 300));
    CHECK(q.in_flight == 2 && WcnTxOldest(&q) == 3 && q.sent_ms[3] == 100 && q.bytes[1] == 70 && q.kind[1] == 2);
    /* not ours: cookie 0, out of range, mac or pool bits, wrong address, address above 4 GB */
    CHECK(!WcnTxDone(&q, 0, base, base) && !WcnTxDone(&q, (WcnTxSlots + 1) << 2, base + WcnTxBlockBytes, base));
    CHECK(!WcnTxDone(&q, 3 << 2 | 1, base + 2 * 2048, base) && !WcnTxDone(&q, 3 << 2 | 1 << 19, base + 2 * 2048, base));
    CHECK(!WcnTxDone(&q, 0xFFFFF, base, base));
    CHECK(!WcnTxDone(&q, 3 << 2, base, base) && !WcnTxDone(&q, 3 << 2, base + 2 * 2048 + 4, base));
    CHECK(!WcnTxDone(&q, 3 << 2, 0x100000000ull + base + 2 * 2048, base));
    CHECK(q.in_flight == 2);
    CHECK(WcnTxDone(&q, 3 << 2, base + 2 * 2048, base) == 3 && WcnTxOldest(&q) == 1);
    CHECK(WcnTxDone(&q, 1 << 2, base, base) == 1 && !WcnTxOldest(&q) && !q.in_flight);
    CHECK(WcnTxTake(&q) == 3 && WcnTxTake(&q) == 1 && !WcnTxTake(&q));
    /* random traffic: no slot is lost or given twice, frames leave in order, completions in any order */
    {
        uint32_t seed = 12345;
        unsigned flight[WcnTxSlots], flights = 0, order[WcnTxSlots], head = 0, count = 0;
        unsigned char used[WcnTxSlots + 1] = {0};
        WcnTxQueueInit(&q);
        for (unsigned step = 0; step < 1000000; ++step) {
            seed = seed * 1664525u + 1013904223u;
            switch (seed >> 30) {
            case 0: case 1:
                slot = WcnTxTake(&q);
                CHECK((slot != 0) == (flights + count < WcnTxSlots));
                if (!slot) break;
                CHECK(!used[slot]);
                if (seed >> 20 & 1 && seed >> 21 & 1 && seed >> 22 & 1) { WcnTxGiveBack(&q, slot); break; }
                used[slot] = 1;
                WcnTxPut(&q, slot, 100, 82, 1);
                order[(head + count++) % WcnTxSlots] = slot;
                break;
            case 2:
                slot = WcnTxNext(&q, step);
                CHECK(slot == (count ? order[head] : 0));
                if (!slot) break;
                head = (head + 1) % WcnTxSlots; --count;
                flight[flights++] = slot;
                break;
            default:
                if (!flights) break;
                {
                    unsigned k = (seed >> 8) % flights;
                    slot = flight[k];
                    CHECK(WcnTxDone(&q, slot << 2, (uint64_t)base + (slot - 1) * 2048, base) == slot);
                    used[slot] = 0;
                    flight[k] = flight[--flights];
                }
            }
            if (q.in_flight != flights || q.pending_count != count || q.free_count != WcnTxSlots - flights - count) {
                CHECK(!"counts"); break;
            }
        }
    }
}

int main(void)
{
    TestFrame();
    TestEntry();
    TestSlots();
    if (failed) return 1;
    puts("tx3: all checks passed");
    return 0;
}
