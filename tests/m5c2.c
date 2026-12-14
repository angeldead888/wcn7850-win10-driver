/* M5c2 model test: the DHCP DISCOVER frame, its TCL entry and bank, WBM completion, DHCP reply parsing and the
   payload offset of a received frame. Bits: build/ref-layout-m5c2-0.7.0.40.md. */
#include "../src/tx_m5c2.h"
#include "../src/rx_m5c.h"
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static const uint8_t Ap[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02}, Sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};

static uint32_t R32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static unsigned Sum16(const uint8_t *p, size_t n, uint32_t s)
{
    for (size_t i = 0; i < n; i += 2) s += (uint32_t)p[i] << 8 | (i + 1 < n ? p[i + 1] : 0);
    while (s >> 16) s = (s & 0xFFFF) + (s >> 16);
    return s;
}

/* Turns the DISCOVER into the reply of a server: OFFER of 192.0.2.55 by 192.0.2.74. */
static size_t Offer(const uint8_t *discover, uint8_t *ip, uint8_t type)
{
    static const uint8_t opts[] = {54, 4, 10, 131, 38, 74, 0, 255};
    uint8_t *b = ip + 28;
    memcpy(ip, discover + 32, 328);
    ip[20] = 0; ip[21] = 67; ip[22] = 0; ip[23] = 68;
    b[0] = 2;
    b[16] = 10; b[17] = 131; b[18] = 38; b[19] = 55;
    b[242] = type;
    memcpy(b + 243, opts, sizeof(opts));
    return 328;
}

int main(void)
{
    uint8_t f[512], ip[400], e[32], buf[2048];
    WcnTxStatus s;
    WcnDhcpReply r;
    size_t n;
    memset(f, 0xEE, sizeof(f));
    CHECK(WcnDhcpDiscover(Ap, Sta, 0x11223344, f, WcnDhcpFrameBytes - 1) == 0);
    n = WcnDhcpDiscover(Ap, Sta, 0x11223344, f, sizeof(f));
    CHECK(n == 360 && f[360] == 0xEE);
    {
        static const uint8_t head[32] = {0x08, 0x01, 0, 0, 0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x01,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0, 0, 0xaa, 0xaa, 3, 0, 0, 0, 8, 0};
        static const uint8_t boot[12] = {1, 1, 6, 0, 0x11, 0x22, 0x33, 0x44, 0, 0, 0, 0};   /* flags 0 */
        static const uint8_t opt[] = {0x63, 0x82, 0x53, 0x63, 53, 1, 1, 61, 7, 1, 0x02, 0x00, 0x00, 0x00, 0x00, 0x01,
                                      55, 4, 1, 3, 6, 51, 255, 0};
        const uint8_t *p = f + 32;
        CHECK(!memcmp(f, head, 32));
        CHECK(p[0] == 0x45 && p[2] == 1 && p[3] == 0x48 && p[8] == 64 && p[9] == 17 && R32(p + 12) == 0 && R32(p + 16) == 0xFFFFFFFF);
        CHECK(Sum16(p, 20, 0) == 0xFFFF);
        CHECK(p[10] == 0x79 && p[11] == 0xA6);                  /* well known checksum of id 0, 328 bytes, TTL 64 */
        CHECK(p[20] == 0 && p[21] == 68 && p[22] == 0 && p[23] == 67 && p[24] == 1 && p[25] == 0x34);
        CHECK(Sum16(p + 20, 308, 0xFFFF + 0xFFFF + 17 + 308) == 0xFFFF);
        CHECK(!memcmp(p + 28, boot, 12) && !memcmp(p + 56, Sta, 6) && !memcmp(p + 264, opt, sizeof(opt)));
        for (int i = 0; i < 16; ++i) CHECK(p[40 + i] == 0);
    }
    /* TCL entry: what qwz_hal_tx_cmd_desc_setup writes for this frame */
    CHECK(WcnTclEntry(e, 0x98765200, 360, 0, 11, 0xA) == 32);
    CHECK(R32(e) == 0x98765200 && R32(e + 4) == 0x500 && R32(e + 8) == 0 && R32(e + 12) == 0x10000);
    CHECK(R32(e + 16) == 360 && R32(e + 20) == 1 && R32(e + 24) == 0x00A0000B && R32(e + 28) == 0);
    CHECK(WcnTclEntry(e, 0x98765200, 360, 5, 11, 0x1A) == 32 && R32(e + 4) == (0x500u | 20u << 12) && R32(e + 24) == 0x00A0000B);
    CHECK(!WcnTclEntry(e, 0x198765200ull, 360, 0, 11, 0) && !WcnTclEntry(e, 0, 360, 0, 11, 0) && !WcnTclEntry(e, 1, 0, 0, 11, 0));
    {
        volatile uint32_t bank = WcnTclBankConfig, reg = WcnTclBankRegister;
        CHECK(bank == 0x4A02 && reg == 0xA4408C);
    }
    /* completions */
    memset(e, 0, 32);
    e[5] = 0x05; e[8] = 0; e[15] = 0x02; e[16] = 0xD0; e[28] = 2;
    WcnTxComplete(e, &s);
    CHECK(s.ok && s.source == WcnTxSourceTqm && s.cookie == 0 && s.tries == 2 && s.ack_rssi == 0xD0 && s.peer_id == 2);
    e[9] = 0x20; WcnTxComplete(e, &s); CHECK(!s.ok && s.reason == 1);
    e[9] = 0; e[8] = 3; WcnTxComplete(e, &s); CHECK(s.ok && s.source == WcnTxSourceFw);
    e[8] = 3; e[9] = 0x40; WcnTxComplete(e, &s); CHECK(!s.ok && s.reason == 2);
    e[8] = 0; e[9] = 0; e[10] = 2; WcnTxComplete(e, &s); CHECK(!s.ok && s.reason == 16); e[10] = 0;   /* 6-bit reason */
    e[8] = 2; e[9] = 0; WcnTxComplete(e, &s); CHECK(!s.ok);
    /* replies */
    n = Offer(f, ip, 2);
    CHECK(WcnDhcpParse(ip, n, 0x11223344, Sta, &r) == WcnDhcpOffer);
    CHECK(r.yiaddr[0] == 10 && r.yiaddr[3] == 55 && r.server[2] == 38 && r.server[3] == 74);
    CHECK(!WcnDhcpParse(ip, n, 0x11223345, Sta, &r) && !WcnDhcpParse(ip, n, 0x11223344, Ap, &r));
    CHECK(!WcnDhcpParse(ip, n - 1, 0x11223344, Sta, &r));
    CHECK(WcnDhcpParse(ip, n + 20, 0x11223344, Sta, &r) == WcnDhcpOffer);   /* trailing bytes */
    Offer(f, ip, 6); CHECK(WcnDhcpParse(ip, n, 0x11223344, Sta, &r) == 6);
    Offer(f, ip, 2); ip[6] = 0x20; CHECK(!WcnDhcpParse(ip, n, 0x11223344, Sta, &r));
    Offer(f, ip, 2); ip[28 + 244] = 200; CHECK(WcnDhcpParse(ip, n, 0x11223344, Sta, &r) == 2 && !r.server[0]);
    CHECK(!WcnDhcpParse(f + 32, 328, 0x11223344, Sta, &r));                 /* our own request */
    /* the OFFER as received: descriptor, header to us, payload offset, parse */
    {
        WcnRxFrame rx;
        memset(buf, 0, sizeof(buf));
        buf[51] = 0x30; buf[80] = 0x68; buf[81] = 1; buf[85] = 1; buf[135] = 0x80; buf[196] = 1;
        memcpy(buf + 212, Sta, 6); memcpy(buf + 218, Ap, 6);
        buf[400] = 8; buf[401] = 2;
        memcpy(buf + 404, Sta, 6); memcpy(buf + 410, Ap, 6); memcpy(buf + 416, Ap, 6);
        memcpy(buf + 424, f + 24, 8);
        Offer(f, buf + 432, 2);
        WcnRxDecode(buf, sizeof(buf), Ap, Sta, &rx);
        CHECK(rx.kind == WcnRxDataFromAp && rx.ethertype == 0x0800 && rx.payload == 432 && rx.msdu_len == 360);
        CHECK(!memcmp(rx.dst, Sta, 6));
        CHECK(WcnDhcpParse(buf + rx.payload, rx.offset + rx.msdu_len - rx.payload, 0x11223344, Sta, &r) == WcnDhcpOffer);
    }
    if (failed) return 1;
    puts("m5c2: all checks passed");
    return 0;
}
