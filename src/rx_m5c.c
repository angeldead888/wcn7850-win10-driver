#include "rx_m5c.h"
#include "htt_m4a.h"
#include <string.h>

static uint16_t Get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* hal_reo_dest_ring: buf_addr_info (8), rx_mpdu_info (8), rx_msdu_info (4), buf_va (8), info0 (4). */
void WcnReoDecode(const uint8_t p[WcnReoEntryBytes], WcnReoEntry *e)
{
    uint32_t info1 = Get32(p + 4);
    memset(e, 0, sizeof(*e));
    e->paddr = (uint64_t)(info1 & 0xFF) << 32 | Get32(p);
    e->rbm = (uint8_t)((info1 >> 8) & 0xF);
    e->cookie = info1 >> 12;
    e->meta = Get32(p + 12);
    e->peer_id = (uint16_t)e->meta;      /* RX_MPDU_DESC_META_DATA_PEER_ID */
    e->msdu_info = Get32(p + 16);
    e->first = (uint8_t)(e->msdu_info & 1);
    e->last = (uint8_t)((e->msdu_info >> 1) & 1);
    e->continuation = (uint8_t)((e->msdu_info >> 2) & 1);
    e->va = (uint64_t)Get32(p + 24) << 32 | Get32(p + 20);
    e->info0 = Get32(p + 28);
    e->link_desc = (uint8_t)(e->info0 & 1);
    e->push_reason = (uint8_t)((e->info0 >> 1) & 3);
    e->error_code = (uint8_t)((e->info0 >> 3) & 0x1F);
}

int WcnRxBufferIndex(uint32_t cookie)
{
    uint32_t page = cookie >> 9, index;
    if (page < WcnRxSptFirstPage) return -1;
    index = (page - WcnRxSptFirstPage) * WcnSptEntries + (cookie & (WcnSptEntries - 1));
    return index < WcnRefillBuffers ? (int)index : -1;
}

/* qwz_hw_wcn7850_dp_rx_h_mpdu_err (qwz.c:1427). */
static uint8_t Errors(uint32_t info13)
{
    unsigned e = 0;
    if (info13 & 1u << 31) e |= WcnRxErrFcs;
    if (info13 & 1u << 29) e |= WcnRxErrDecrypt;
    if (info13 & 1u << 28) e |= WcnRxErrMic;
    if (info13 & 1u << 12) e |= WcnRxErrAmsdu;
    if (info13 & 1u << 16) e |= WcnRxErrOverflow;
    if (info13 & 1u << 17) e |= WcnRxErrMsduLen;
    if (info13 & 1u << 27) e |= WcnRxErrMpduLen;
    return (uint8_t)e;
}

/* addr4 only with both DS bits, QoS control with the QoS subtype, HT control with QoS and the order bit */
unsigned WcnRxHeaderBytes(const uint8_t *fc)
{
    unsigned n = 24u + ((fc[1] & 3) == 3 ? 6u : 0u);
    if ((fc[0] & 0x0C) == 0x08 && (fc[0] & 0x80)) n += 2u + ((fc[1] & 0x80) ? 4u : 0u);
    return n;
}

/* An EAPOL nonce is at 17 of the EAPOL header: 31 bytes into an Ethernet frame, 49 into the shortest native wifi
   one. A wrong header length gives 36 + 8 at most. */
unsigned WcnRxLoggedBytes(const uint8_t *frame, const WcnRxFrame *f)
{
    if (f->decap != WcnRxDecapNativeWifi && f->decap != WcnRxDecapRaw) return WcnEthHeader;
    return WcnRxHeaderBytes(frame) + 8;
}

/* 802.11 header of a data MSDU in native wifi decap. 0 or a WcnEth* refusal. */
static int Header(const uint8_t *buffer, size_t bytes, const WcnRxFrame *f, unsigned *header)
{
    const uint8_t *p = buffer + f->offset;
    if (f->kind != WcnRxDataFromAp || f->decap != WcnRxDecapNativeWifi || f->msdu_len < 24 ||
        f->offset > bytes || f->msdu_len > bytes - f->offset) return WcnEthNotData;
    if ((p[1] & 3) != 2) return WcnEthHeaderBad;
    *header = WcnRxHeaderBytes(p);
    return *header > WcnRxNwifiHeaderMax ? WcnEthHeaderBad : 0;
}

/* RFC 1042 or bridge tunnel header with an ethertype, at offset at of the frame */
static int Snap(const uint8_t *p, const WcnRxFrame *f, unsigned at)
{
    const uint8_t *llc = p + at;
    return f->msdu_len >= at + 8u && llc[0] == 0xAA && llc[1] == 0xAA && llc[2] == 3 && !llc[3] && !llc[4] &&
           (!llc[5] || llc[5] == 0xF8) && llc[6] >= 6;
}

static int Copy(const uint8_t *p, const WcnRxFrame *f, unsigned at, const uint8_t mac[6], uint8_t *out, size_t capacity,
                size_t *length)
{
    size_t body = f->msdu_len - at - 8u;
    if (!memcmp(p + 16, mac, 6)) return WcnEthEcho;
    if (body + WcnEthHeader > WcnEthMax || body + WcnEthHeader > capacity) return WcnEthTooLong;
    memcpy(out, p + 4, 6);               /* DA = addr1, SA = addr3 */
    memcpy(out + 6, p + 16, 6);
    memcpy(out + 12, p + at + 6, 2);
    memcpy(out + WcnEthHeader, p + at + 8, body);
    *length = WcnEthHeader + body;
    return WcnEthOk;
}

int WcnRxToEthernet(const uint8_t *buffer, size_t bytes, const WcnRxFrame *f, const uint8_t mac[6],
                    uint8_t *out, size_t capacity, size_t *length)
{
    const uint8_t *p = buffer + f->offset;
    unsigned header = 0;
    int refused = Header(buffer, bytes, f, &header);
    *length = 0;
    if (refused) return refused;
    if (p[1] & 0x40) return WcnEthProtected;
    if (!Snap(p, f, header)) return WcnEthNoSnap;
    return Copy(p, f, header, mac, out, capacity, length);
}

int WcnRxToEthernetRsn(const uint8_t *buffer, size_t bytes, const WcnRxFrame *f, const uint8_t mac[6],
                       uint8_t *out, size_t capacity, size_t *length, int *llc)
{
    const uint8_t *p = buffer + f->offset;
    unsigned header = 0;
    int refused = Header(buffer, bytes, f, &header), decrypted = f->decrypt == WcnRxDecryptOk;
    *length = 0;
    *llc = -1;
    if (refused) return decrypted && f->kind == WcnRxDataFromAp ? WcnEthUnknown : refused;
    if (!decrypted && (p[1] & 0x40)) return WcnEthProtected;
    if (Snap(p, f, header)) *llc = 0;
    else if (decrypted && Snap(p, f, header + 8)) *llc = 8;
    else return decrypted ? WcnEthUnknown : WcnEthOpen;
    if (!decrypted && (p[header + 6] != 0x88 || p[header + 7] != 0x8E)) return WcnEthOpen;
    return Copy(p, f, header + (unsigned)*llc, mac, out, capacity, length);
}

void WcnRxDecode(const uint8_t *b, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6], WcnRxFrame *f)
{
    const uint8_t *a1, *p;
    uint32_t info5, info4, info2;
    unsigned header;
    memset(f, 0, sizeof(*f));
    f->kind = WcnRxBadLength;
    if (bytes < WcnRxDescBytes) return;
    info5 = Get16(b + WcnRxInfo5);
    info2 = Get32(b + WcnRxInfo2);
    info4 = Get32(b + WcnRxInfo4);
    f->pad = (uint8_t)((info5 >> 10) & 3);
    f->first = (uint8_t)((info5 >> 12) & 1);
    f->last = (uint8_t)((info5 >> 13) & 1);
    f->msdu_len = (uint16_t)(Get32(b + WcnRxInfo10) & 0x3FFF);
    f->decap = (uint8_t)((Get32(b + WcnRxInfo11) >> 8) & 3);
    f->phy_meta = Get32(b + WcnRxPhyMeta);
    f->errors = Errors(Get32(b + WcnRxInfo13));
    f->decrypt = (uint8_t)((Get32(b + WcnRxInfo14) >> 10) & 7);
    f->tid = (uint8_t)((info2 >> 15) & 0xF);
    f->fc_valid = (uint8_t)(info4 & 1);
    f->seq = (uint16_t)(info4 >> 20);
    f->sw_peer_id = Get16(b + WcnRxSwPeer);
    f->fc = Get16(b + WcnRxFrameCtl);
    f->mpdu_fc = f->fc;
    f->qos_valid = (uint8_t)((info4 & WcnRxQosCtrlValid) != 0);
    f->offset = WcnRxDescBytes + f->pad;
    memcpy(f->addr2, b + WcnRxAddr2, 6);
    a1 = b + WcnRxAddr1;
    /* the order of qwz_dp_rx_process_msdu */
    if (!(Get32(b + WcnRxInfo14) & 1u << 31)) { f->kind = WcnRxNotDone; return; }
    if (!f->fc_valid || (a1[4] == 0x84 && a1[5] == 0xE1)) { f->kind = WcnRxInternal; return; }
    if (!(a1[0] & 1) && memcmp(a1, mac, 6)) { f->kind = WcnRxForeign; return; }
    if (f->offset + f->msdu_len > bytes) return;
    if (f->errors) { f->kind = WcnRxDescError; return; }
    if (f->decap != WcnRxDecapNativeWifi && f->decap != WcnRxDecapRaw) { f->kind = WcnRxBadDecap; return; }
    p = b + f->offset;
    if (f->msdu_len < 24) return;
    if (memcmp(p + 4, a1, 6) || memcmp(p + 10, f->addr2, 6)) { f->kind = WcnRxMismatch; return; }
    f->fc = Get16(p);
    if ((p[0] & 0x0C) != 0x08) { f->kind = WcnRxNotData; return; }
    /* addresses by the DS bits; 4-address frames carry the source in addr4. 0.7.0.64 (H1): addr4 is read only when
       the frame holds it (msdu_len >= 30; before only 24 was checked) */
    if ((p[1] & 3) == 3 && f->msdu_len < 30) return;
    memcpy(f->dst, (p[1] & 1) ? p + 16 : p + 4, 6);
    memcpy(f->src, (p[1] & 2) ? ((p[1] & 1) ? p + 24 : p + 16) : p + 10, 6);
    header = WcnRxHeaderBytes(p);
    if (p[0] & 0x40) { f->kind = WcnRxNull; return; }
    if (f->msdu_len < header + 8) return;
    p += header;
    if (p[0] == 0xAA && p[1] == 0xAA && p[2] == 3) {
        f->ethertype = (uint16_t)(p[6] << 8 | p[7]);
        f->payload = f->offset + header + 8;
    }
    f->kind = (b[f->offset + 1] & 2) && !memcmp(f->addr2, bssid, 6) ? WcnRxDataFromAp : WcnRxDataOther;
}

const char *WcnRxKindName(int kind)
{
    static const char *const names[WcnRxKinds] = {
        "DataFromAp", "DataOther", "Null", "NotData", "Internal", "Foreign",
        "NotDone", "BadLength", "DescError", "BadDecap", "Mismatch"
    };
    return kind >= 0 && kind < WcnRxKinds ? names[kind] : "?";
}
