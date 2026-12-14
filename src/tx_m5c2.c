#include "tx_m5c2.h"
#include <string.h>

static void Put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void Be16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static unsigned GetBe16(const uint8_t *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

static uint32_t Sum(uint32_t sum, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) sum += i & 1 ? p[i] : (uint32_t)p[i] << 8;
    return sum;
}

static unsigned Fold(uint32_t sum)
{
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return ~sum & 0xFFFF;
}

size_t WcnDhcpDiscover(const uint8_t bssid[6], const uint8_t mac[6], uint32_t xid, uint8_t *out, size_t capacity)
{
    static const uint8_t llc[8] = {0xAA, 0xAA, 3, 0, 0, 0, 8, 0};
    static const uint8_t cookie[4] = {0x63, 0x82, 0x53, 0x63};
    uint8_t *ip, *udp, *b, *o;
    unsigned sum;
    if (!bssid || !mac || !out || capacity < WcnDhcpFrameBytes) return 0;
    memset(out, 0, WcnDhcpFrameBytes);
    /* data, to DS, non-QoS (qwz_dp_tx_encap_nwifi strips QoS): addr1 BSSID, addr2 STA, addr3 broadcast */
    out[0] = 0x08;
    out[1] = 0x01;
    memcpy(out + 4, bssid, 6);
    memcpy(out + 10, mac, 6);
    memset(out + 16, 0xFF, 6);
    memcpy(out + 24, llc, 8);
    ip = out + 32;
    udp = ip + 20;
    b = udp + 8;
    ip[0] = 0x45;
    Be16(ip + 2, 20 + 8 + WcnDhcpBootpBytes);
    ip[8] = 64;
    ip[9] = 17;
    memset(ip + 16, 0xFF, 4);            /* 0.0.0.0 -> 255.255.255.255 */
    Be16(ip + 10, Fold(Sum(0, ip, 20)));
    Be16(udp, 68);
    Be16(udp + 2, 67);
    Be16(udp + 4, 8 + WcnDhcpBootpBytes);
    b[0] = 1;                            /* BOOTREQUEST, Ethernet, 6 bytes; flags 0: unicast reply */
    b[1] = 1;
    b[2] = 6;
    Be16(b + 4, xid >> 16);
    Be16(b + 6, xid & 0xFFFF);
    memcpy(b + 28, mac, 6);
    memcpy(b + 236, cookie, 4);
    o = b + 240;
    *o++ = 53; *o++ = 1; *o++ = 1;       /* DISCOVER */
    *o++ = 61; *o++ = 7; *o++ = 1;       /* client identifier */
    memcpy(o, mac, 6);
    o += 6;
    *o++ = 55; *o++ = 4; *o++ = 1; *o++ = 3; *o++ = 6; *o++ = 51;
    *o = 255;
    sum = Fold(Sum(Sum(17 + 8 + WcnDhcpBootpBytes, ip + 12, 8), udp, 8 + WcnDhcpBootpBytes));
    Be16(udp + 6, sum ? sum : 0xFFFF);
    return WcnDhcpFrameBytes;
}

size_t WcnTclEntry(uint8_t out[WcnTclEntryBytes], uint64_t paddr, unsigned bytes, unsigned msdu_id,
                   unsigned ast_index, unsigned ast_hash)
{
    uint32_t desc_id = msdu_id << 2;     /* DP_TX_DESC_ID: mac 0, pool 0 */
    if (!out || !paddr || paddr >> 32 || !bytes || bytes > 0xFFFF || msdu_id >= 32768 || ast_index > 0xFFFFF) return 0;
    memset(out, 0, WcnTclEntryBytes);
    Put32(out, (uint32_t)paddr);
    Put32(out + 4, (uint32_t)WcnTclRbm << 8 | desc_id << 12);
    Put32(out + 8, 0);                   /* DESC_TYPE buffer, BANK_ID 0 */
    Put32(out + 12, (uint32_t)WcnTclMeta << 16);
    Put32(out + 16, bytes);              /* PKT_OFFSET 0 */
    Put32(out + 20, 1);                  /* TID_OVERWRITE, TID 0 (non-QoS 16 masked to 4 bits), pmac 0, vdev 0 */
    Put32(out + 24, ast_index | (ast_hash & 0xF) << 20);
    return WcnTclEntryBytes;
}

void WcnTxComplete(const uint8_t p[32], WcnTxStatus *s)
{
    memset(s, 0, sizeof(*s));
    s->info0 = Get32(p + 8);
    s->info1 = Get32(p + 12);
    s->info2 = Get32(p + 16);
    s->paddr = Get32(p) | (uint64_t)(Get32(p + 4) & 0xFF) << 32;
    s->cookie = Get32(p + 4) >> 12;
    s->source = (uint8_t)(s->info0 & 7);
    /* TQM release reason: 4 bits in qwz, 6 in ath12k, the wider one is taken; HTT status of a FW release: 4 bits */
    s->reason = (uint8_t)((s->info0 >> 13) & (s->source == WcnTxSourceTqm ? 0x3F : 0xF));
    s->tries = (uint8_t)((s->info1 >> 24) & 0x7F);
    s->ack_rssi = (uint8_t)s->info2;
    s->peer_id = (uint16_t)Get32(p + 28);
    s->ok = (uint8_t)(s->reason == 0 && (s->source == WcnTxSourceTqm || s->source == WcnTxSourceFw));
}

int WcnDhcpParse(const uint8_t *ip, size_t bytes, uint32_t xid, const uint8_t mac[6], WcnDhcpReply *r)
{
    size_t header, total, off;
    const uint8_t *udp, *b;
    memset(r, 0, sizeof(*r));
    if (!ip || bytes < 20 || ip[0] >> 4 != 4) return 0;
    header = (size_t)(ip[0] & 0xF) * 4;
    total = GetBe16(ip + 2);
    if (header < 20 || total > bytes || total < header + 8 + 240 || ip[9] != 17 || (GetBe16(ip + 6) & 0x3FFF)) return 0;
    udp = ip + header;
    b = udp + 8;
    if (GetBe16(udp) != 67 || GetBe16(udp + 2) != 68 || b[0] != 2 || GetBe16(b + 4) != xid >> 16 ||
        GetBe16(b + 6) != (xid & 0xFFFF) || memcmp(b + 28, mac, 6) || b[236] != 0x63 || b[237] != 0x82 ||
        b[238] != 0x53 || b[239] != 0x63) return 0;
    memcpy(r->yiaddr, b + 16, 4);
    total -= header + 8;                 /* BOOTP bytes */
    for (off = 240; off < total && b[off] != 255;) {
        size_t len;
        if (!b[off]) { ++off; continue; }
        if (off + 2 > total) break;
        len = b[off + 1];
        if (off + 2 + len > total) break;
        if (b[off] == 53 && len == 1) r->type = b[off + 2];
        if (b[off] == 54 && len == 4) memcpy(r->server, b + off + 2, 4);
        off += 2 + len;
    }
    return r->type;
}
