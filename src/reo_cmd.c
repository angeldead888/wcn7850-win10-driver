#include "reo_cmd.h"
#include <string.h>

typedef char WcnReoCmdFits[(WcnReoCmdBytes == 48 && WcnReoStatusBytes == 112 &&
                            WCN_SIZEOF_hal_reo_update_rx_queue <= WCN_SIZEOF_hal_reo_get_queue_stats) ? 1 : -1];

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void Put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

static unsigned Shift(uint32_t mask)
{
    unsigned s = 0;
    while (mask && !(mask & 1)) { mask >>= 1; ++s; }
    return s;
}

/* FIELD_PREP / FIELD_GET */
static uint32_t Prep(uint32_t mask, uint32_t v) { return (v << Shift(mask)) & mask; }
static uint32_t Field(uint32_t mask, uint32_t v) { return (v & mask) >> Shift(mask); }

enum { Desc = WCN_OFF_hal_tlv_64_hdr_value };

/* TLV header and command header; the rest of the entry is cleared. 0: not usable. */
static unsigned Begin(uint8_t *entry, uint64_t qdesc, uint32_t tag, uint32_t length)
{
    uint32_t info0;
    if (!entry || !qdesc || (qdesc >> 32) || (qdesc & 127)) return 0;
    info0 = Get32(entry + Desc + WCN_OFF_hal_reo_get_queue_stats_cmd);
    if (!Field(WCN_HAL_REO_CMD_HDR_INFO0_CMD_NUMBER, info0)) return 0;
    Put32(entry, Prep(WCN_HAL_TLV_HDR_TAG, tag) | Prep(WCN_HAL_TLV_HDR_LEN, length));
    Put32(entry + 4, 0);
    /* we always want the status: it is the only answer of REO */
    Put32(entry + Desc, info0 | WCN_HAL_REO_CMD_HDR_INFO0_STATUS_REQUIRED);
    memset(entry + Desc + WCN_OFF_hal_reo_get_queue_stats_queue_addr_lo, 0,
           WcnReoCmdBytes - Desc - WCN_OFF_hal_reo_get_queue_stats_queue_addr_lo);
    Put32(entry + Desc + WCN_OFF_hal_reo_get_queue_stats_queue_addr_lo, (uint32_t)qdesc);
    return Field(WCN_HAL_REO_CMD_HDR_INFO0_CMD_NUMBER, info0);
}

unsigned WcnReoCmdQueueStats(uint8_t *entry, uint64_t qdesc, int clear)
{
    unsigned num = Begin(entry, qdesc, WCN_HAL_REO_GET_QUEUE_STATS, WCN_SIZEOF_hal_reo_get_queue_stats);
    if (num)
        Put32(entry + Desc + WCN_OFF_hal_reo_get_queue_stats_info0,
              Prep(WCN_HAL_REO_GET_QUEUE_STATS_INFO0_QUEUE_ADDR_HI, (uint32_t)(qdesc >> 32)) |
              (clear ? WCN_HAL_REO_GET_QUEUE_STATS_INFO0_CLEAR_STATS : 0));
    return num;
}

static unsigned Update(uint8_t *entry, uint64_t qdesc, uint32_t info0, uint32_t info1, uint32_t info2)
{
    unsigned num = Begin(entry, qdesc, WCN_HAL_REO_UPDATE_RX_REO_QUEUE, WCN_SIZEOF_hal_reo_update_rx_queue);
    if (!num) return 0;
    Put32(entry + Desc + WCN_OFF_hal_reo_update_rx_queue_info0,
          Prep(WCN_HAL_REO_UPD_RX_QUEUE_INFO0_QUEUE_ADDR_HI, (uint32_t)(qdesc >> 32)) | info0);
    Put32(entry + Desc + WCN_OFF_hal_reo_update_rx_queue_info1, info1);  /* rx_queue_num 0: not updated (qwz) */
    Put32(entry + Desc + WCN_OFF_hal_reo_update_rx_queue_info2, info2);  /* pn[4] stay 0 */
    return num;
}

unsigned WcnReoCmdUpdatePn(uint8_t *entry, uint64_t qdesc, int enable)
{
    /* qwz: ba_window_size 0 -> 1 -> 2, written as 2 - 1 but not marked for update */
    uint32_t info2 = Prep(WCN_HAL_REO_UPD_RX_QUEUE_INFO2_BA_WINDOW_SIZE, 1);
    if (enable) info2 |= Prep(WCN_HAL_REO_UPD_RX_QUEUE_INFO2_PN_SIZE, WCN_HAL_RX_REO_QUEUE_PN_SIZE_48);
    return Update(entry, qdesc,
                  WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN | WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN_SIZE |
                  WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN_VALID | WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN_CHECK |
                  WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_SVLD,
                  enable ? WCN_HAL_REO_UPD_RX_QUEUE_INFO1_PN_CHECK : 0, info2);
}

unsigned WcnReoCmdUpdateBa(uint8_t *entry, uint64_t qdesc, unsigned window, int ssn_valid, unsigned ssn)
{
    uint32_t info0 = WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_BA_WINDOW_SIZE, info2;
    if (!window || window > WcnReoBaWindowMax || (ssn_valid && ssn > 0xFFF)) return 0;
    if (window == 1) window = 2;
    info2 = Prep(WCN_HAL_REO_UPD_RX_QUEUE_INFO2_BA_WINDOW_SIZE, window - 1);
    if (ssn_valid) {
        info0 |= WCN_HAL_REO_UPD_RX_QUEUE_INFO0_UPD_SSN;
        info2 |= Prep(WCN_HAL_REO_UPD_RX_QUEUE_INFO2_SSN, ssn);
    }
    return Update(entry, qdesc, info0, 0, info2);
}

unsigned WcnReoSrcFree(uint32_t hp, uint32_t tp, uint32_t ring_words, uint32_t entry_words)
{
    if (!entry_words || !ring_words || ring_words % entry_words || hp >= ring_words || tp >= ring_words ||
        hp % entry_words || tp % entry_words) return 0;
    return (unsigned)(((tp + ring_words - hp - entry_words) % ring_words) / entry_words);
}

int WcnReoDstNext(uint32_t *tp, uint32_t hp, uint32_t ring_words, uint32_t entry_words)
{
    uint32_t at = *tp;
    if (!entry_words || !ring_words || ring_words % entry_words || at >= ring_words || hp >= ring_words ||
        at % entry_words || hp % entry_words || at == hp) return -1;
    *tp = (at + entry_words) % ring_words;
    return (int)at;
}

int WcnReoStatusParse(const uint8_t *entry, size_t bytes, WcnReoStatus *s)
{
    const uint8_t *d = entry + Desc, *q = d;
    uint32_t tl, info0;
    memset(s, 0, sizeof(*s));
    if (bytes < WCN_SIZEOF_hal_tlv_64_hdr + WCN_SIZEOF_hal_reo_status_hdr) return WcnReoStatusShort;
    tl = Get32(entry);
    s->tag = (uint16_t)Field(WCN_HAL_SRNG_TLV_HDR_TAG, tl);
    s->length = (uint16_t)Field(WCN_HAL_SRNG_TLV_HDR_LEN, tl);
    info0 = Get32(d + WCN_OFF_hal_reo_status_hdr_info0);
    s->info0 = info0;
    s->cmd_num = (uint16_t)Field(WCN_HAL_REO_STATUS_HDR_INFO0_STATUS_NUM, info0);
    s->exec_time = (uint16_t)Field(WCN_HAL_REO_STATUS_HDR_INFO0_EXEC_TIME, info0);
    s->exec_status = (uint8_t)Field(WCN_HAL_REO_STATUS_HDR_INFO0_EXEC_STATUS, info0);
    s->timestamp = Get32(d + WCN_OFF_hal_reo_status_hdr_timestamp);
    if (s->tag == WCN_HAL_REO_UPDATE_RX_REO_QUEUE_STATUS) {
        /* H1: all 17 UPDATE replies fill the same status payload as GET_STATS. */
        if (s->length != WcnReoStatusBytes - WCN_SIZEOF_hal_tlv_64_hdr) return WcnReoStatusBadLength;
        return bytes < WcnReoStatusBytes ? WcnReoStatusShort : WcnReoStatusOk;
    }
    if (s->tag != WCN_HAL_REO_GET_QUEUE_STATS_STATUS) return WcnReoStatusUnknown;
    if (bytes < WcnReoStatusBytes) return WcnReoStatusShort;
    if (s->length != WCN_SIZEOF_hal_reo_get_queue_stats_status) return WcnReoStatusBadLength;
    info0 = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_info0);
    s->ssn = (uint16_t)Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO0_SSN, info0);
    s->cur_idx = (uint16_t)Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO0_CUR_IDX, info0);
    for (unsigned i = 0; i < 4; ++i) s->pn[i] = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_pn + 4 * i);
    s->enqueue_ts = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_last_rx_enqueue_timestamp);
    s->dequeue_ts = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_last_rx_dequeue_timestamp);
    for (unsigned i = 0; i < 9; ++i) s->bitmap[i] = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_rx_bitmap + 4 * i);
    info0 = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_info1);
    s->mpdu_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO1_MPDU_COUNT, info0);
    s->msdu_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO1_MSDU_COUNT, info0);
    info0 = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_info2);
    s->timeout_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO2_TIMEOUT_COUNT, info0);
    s->fdtb_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO2_FDTB_COUNT, info0);
    s->duplicate_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO2_DUPLICATE_COUNT, info0);
    info0 = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_info3);
    s->fio_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO3_FIO_COUNT, info0);
    s->bar_count = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO3_BAR_RCVD_CNT, info0);
    s->num_mpdu = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_num_mpdu_frames);
    s->num_msdu = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_num_msdu_frames);
    s->total_bytes = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_total_bytes);
    /* info4: in qwz HOLE_COUNT (27:12) overlaps WINDOW_JMP2K (15:12); hole count is not decoded, info4 goes raw */
    s->info4 = Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_info4);
    s->late_rx_mpdu = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO4_LATE_RX_MPDU, s->info4);
    s->window_jump_2k = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO4_WINDOW_JMP2K, s->info4);
    s->looping = Field(WCN_HAL_REO_GET_QUEUE_STATS_STATUS_INFO5_LOOPING_CNT,
                       Get32(q + WCN_OFF_hal_reo_get_queue_stats_status_info5));
    return WcnReoStatusOk;
}

void WcnReoPendingReset(WcnReoPending *p) { memset(p, 0, sizeof(*p)); }

int WcnReoPendingAdd(WcnReoPending *p, unsigned num, unsigned kind, unsigned queue)
{
    if (!num || num > 0xFFFF || p->count >= WcnReoPendingMax || queue >= WcnReoQueues) return 0;
    for (unsigned i = 0; i < p->count; ++i)
        if (p->num[i] == num) return 0;
    p->num[p->count] = (uint16_t)num;
    p->kind[p->count] = (uint8_t)kind;
    p->queue[p->count] = (uint8_t)queue;
    ++p->count;
    return 1;
}

int WcnReoPendingTake(WcnReoPending *p, unsigned num, unsigned *kind, unsigned *queue)
{
    for (unsigned i = 0; i < p->count; ++i) {
        if (p->num[i] != num) continue;
        *kind = p->kind[i];
        *queue = p->queue[i];
        --p->count;
        p->num[i] = p->num[p->count];
        p->kind[i] = p->kind[p->count];
        p->queue[i] = p->queue[p->count];
        return 1;
    }
    return 0;
}

const char *WcnReoExecName(unsigned status)
{
    static const char *const names[] = {"Success", "Blocked", "Failed", "ResourceBlocked"};
    return status < 4 ? names[status] : "?";
}

const char *WcnReoStatusTagName(unsigned tag)
{
    switch (tag) {
    case WCN_HAL_REO_GET_QUEUE_STATS_STATUS: return "GetQueueStats";
    case WCN_HAL_REO_FLUSH_QUEUE_STATUS: return "FlushQueue";
    case WCN_HAL_REO_FLUSH_CACHE_STATUS: return "FlushCache";
    case WCN_HAL_REO_UNBLOCK_CACHE_STATUS: return "UnblockCache";
    case WCN_HAL_REO_FLUSH_TIMEOUT_LIST_STATUS: return "FlushTimeoutList";
    case WCN_HAL_REO_DESCRIPTOR_THRESHOLD_REACHED_STATUS: return "DescThresholdReached";
    case WCN_HAL_REO_UPDATE_RX_REO_QUEUE_STATUS: return "UpdateRxQueue";
    default: return "?";
    }
}

int WcnReoDstWritten(uint32_t hp, uint32_t ring_words, uint32_t entry_words)
{
    if (!entry_words || !ring_words || ring_words % entry_words || hp >= ring_words || hp % entry_words) return -1;
    return (int)(hp / entry_words);
}

/* Leave the wrap itself to a single command. Never submit a full ring. */
unsigned WcnReoChunk(unsigned first, unsigned entries, unsigned n)
{
    if (entries < 2 || first >= entries || !n) return 0;
    if (n < entries - first) return n;
    return first == entries - 1 ? 1 : entries - first - 1;
}

int WcnReoAvailable(uint32_t hp, uint32_t tp, uint32_t words, uint32_t stride)
{
    int h = WcnReoDstWritten(hp, words, stride), t = WcnReoDstWritten(tp, words, stride);
    if (h < 0 || t < 0) return -1;
    return h >= t ? h - t : (int)(words / stride) - t + h;
}

static uint16_t Get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

int WcnBaParse(const uint8_t *f, size_t bytes, WcnBaAction *a)
{
    enum { Hdr = 24 };
    const uint8_t *b = f + Hdr;
    size_t need;
    memset(a, 0, sizeof(*a));
    if (!f || bytes < Hdr + 1 || f[0] != WCN_IEEE80211_FC0_SUBTYPE_ACTION) return a->kind = WcnBaNone;
    if (f[1] & WCN_IEEE80211_FC1_PROTECTED) {
        a->category = 0xFF;                       /* encrypted: not read */
        return a->kind = WcnBaProtected;
    }
    a->category = b[0];
    if (a->category != WCN_IEEE80211_CATEG_BA) return a->kind = WcnBaNone;
    if (bytes < Hdr + 2) return a->kind = WcnBaShort;
    a->action = b[1];
    /* category, action and: token, params, timeout, SSN control (9) / token, status, params, timeout (9) /
       params, reason (6) */
    need = a->action == WCN_IEEE80211_ACTION_DELBA ? 6 :
           a->action == WCN_IEEE80211_ACTION_ADDBA_REQ || a->action == WCN_IEEE80211_ACTION_ADDBA_RESP ? 9 : 0;
    if (!need) return a->kind = WcnBaOtherAction;
    if (bytes < Hdr + need) return a->kind = WcnBaShort;
    if (a->action == WCN_IEEE80211_ACTION_DELBA) {
        a->params = Get16(b + 2);
        a->reason = Get16(b + 4);
        a->tid = (uint8_t)Field(WCN_IEEE80211_DELBA_TID_INFO_MASK, a->params);
        a->initiator = (a->params & WCN_IEEE80211_DELBA_INITIATOR) != 0;
        return a->kind = WcnBaDelba;
    }
    a->token = b[2];
    if (a->action == WCN_IEEE80211_ACTION_ADDBA_REQ) {
        a->params = Get16(b + 3);
        a->timeout = Get16(b + 5);
        a->ssn = (uint16_t)(Get16(b + 7) >> 4);
        a->kind = WcnBaAddbaReq;
    } else {
        a->status = Get16(b + 3);
        a->params = Get16(b + 5);
        a->timeout = Get16(b + 7);
        a->kind = WcnBaAddbaResp;
    }
    a->amsdu = (uint8_t)Field(WCN_IEEE80211_ADDBA_AMSDU, a->params);
    a->policy = (uint8_t)Field(WCN_IEEE80211_ADDBA_BA_POLICY, a->params);   /* 1: immediate */
    a->tid = (uint8_t)Field(WCN_IEEE80211_ADDBA_TID_MASK, a->params);
    a->bufsz = (uint16_t)Field(WCN_IEEE80211_ADDBA_BUFSZ_MASK, a->params);
    return a->kind;
}

unsigned WcnBaWindow(unsigned bufsz)
{
    return bufsz >= 1 && bufsz <= WcnReoBaWindowMax ? bufsz : WcnReoBaWindowMax;
}

size_t WcnBaRespFrame(const uint8_t bssid[6], const uint8_t mac[6], const WcnBaAction *req, uint16_t status,
                      uint8_t *out, size_t capacity)
{
    uint32_t params;
    uint16_t timeout;
    if (!bssid || !mac || !req || !out || capacity < WcnBaRespBytes || req->kind != WcnBaAddbaReq || req->tid > 15)
        return 0;
    if (status == WcnBaStatusSuccess) {
        /* only immediate Block Ack is agreed to (input.c:3102-3104: no HTCAP_DELAYEDBA here) */
        if (!(req->params & WCN_IEEE80211_ADDBA_BA_POLICY)) return 0;
        params = WCN_IEEE80211_ADDBA_BA_POLICY | WCN_IEEE80211_ADDBA_AMSDU |
                 Prep(WCN_IEEE80211_ADDBA_TID_MASK, req->tid) |
                 Prep(WCN_IEEE80211_ADDBA_BUFSZ_MASK, WcnBaWindow(req->bufsz));
        timeout = req->timeout;
    } else {
        params = Prep(WCN_IEEE80211_ADDBA_TID_MASK, req->tid);      /* output.c:2006, 2011 */
        timeout = 0;
    }
    memset(out, 0, WcnBaRespBytes);
    out[0] = WCN_IEEE80211_FC0_SUBTYPE_ACTION;
    memcpy(out + 4, bssid, 6);
    memcpy(out + 10, mac, 6);
    memcpy(out + 16, bssid, 6);
    out[24] = WCN_IEEE80211_CATEG_BA;
    out[25] = WCN_IEEE80211_ACTION_ADDBA_RESP;
    out[26] = req->token;
    out[27] = (uint8_t)status;
    out[28] = (uint8_t)(status >> 8);
    out[29] = (uint8_t)params;
    out[30] = (uint8_t)(params >> 8);
    out[31] = (uint8_t)timeout;
    out[32] = (uint8_t)(timeout >> 8);
    return WcnBaRespBytes;
}

const char *WcnBaName(int kind)
{
    static const char *const names[WcnBaKinds] = {
        "None", "AddbaReq", "AddbaResp", "Delba", "OtherAction", "Short", "Protected"
    };
    return kind >= 0 && kind < WcnBaKinds ? names[kind] : "?";
}

typedef char WcnErrEntryFits[(WCN_SIZEOF_hal_reo_dest_ring == 32 && WCN_SIZEOF_hal_wbm_release_ring_rx == 32 &&
                              WCN_OFF_hal_reo_dest_ring_info0 + 4 <= WcnErrEntryBytes &&
                              WCN_OFF_hal_wbm_release_ring_rx_info0 + 4 <= WcnErrEntryBytes) ? 1 : -1];
/* M7-4: every field read for the code is the same in ath12k (only DA_MCBC differs: both are read) */
typedef char WcnErrCodesAgree[(WCN_ATH12K_HAL_REO_DEST_RING_INFO0_BUFFER_TYPE == WCN_HAL_REO_DEST_RING_INFO0_BUFFER_TYPE &&
    WCN_ATH12K_HAL_REO_DEST_RING_INFO0_PUSH_REASON == WCN_HAL_REO_DEST_RING_INFO0_PUSH_REASON &&
    WCN_ATH12K_HAL_REO_DEST_RING_INFO0_ERROR_CODE == WCN_HAL_REO_DEST_RING_INFO0_ERROR_CODE &&
    WCN_ATH12K_HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED == WCN_HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED &&
    WCN_ATH12K_HAL_REO_DEST_RING_ERROR_CODE_PN_CHECK_FAILED == WCN_HAL_REO_DEST_RING_ERROR_CODE_PN_CHECK_FAILED &&
    WCN_ATH12K_HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE == WCN_HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE &&
    WCN_ATH12K_HAL_WBM_RELEASE_INFO0_DESC_TYPE == WCN_HAL_WBM_RELEASE_INFO0_DESC_TYPE &&
    WCN_ATH12K_HAL_WBM_RELEASE_INFO0_RXDMA_PUSH_REASON == WCN_HAL_WBM_RELEASE_INFO0_RXDMA_PUSH_REASON &&
    WCN_ATH12K_HAL_WBM_RELEASE_INFO0_RXDMA_ERROR_CODE == WCN_HAL_WBM_RELEASE_INFO0_RXDMA_ERROR_CODE &&
    WCN_ATH12K_HAL_WBM_RELEASE_INFO0_REO_PUSH_REASON == WCN_HAL_WBM_RELEASE_INFO0_REO_PUSH_REASON &&
    WCN_ATH12K_HAL_WBM_RELEASE_INFO0_REO_ERROR_CODE == WCN_HAL_WBM_RELEASE_INFO0_REO_ERROR_CODE &&
    WCN_ATH12K_HAL_WBM_RELEASE_RX_INFO0_CC_STATUS == WCN_HAL_WBM_RELEASE_RX_INFO0_CC_STATUS &&
    WCN_ATH12K_HAL_WBM_REL_SRC_MODULE_RXDMA == WCN_HAL_WBM_REL_SRC_MODULE_RXDMA &&
    WCN_ATH12K_HAL_WBM_REL_SRC_MODULE_REO == WCN_HAL_WBM_REL_SRC_MODULE_REO) ? 1 : -1];

int WcnReoErrDecode(int ring, const uint8_t *entry, size_t bytes, WcnReoErr *e)
{
    memset(e, 0, sizeof(*e));
    if (!entry || bytes < WcnErrEntryBytes || (ring != WcnErrRingReo && ring != WcnErrRingWbm)) return -1;
    if (ring == WcnErrRingReo) {
        e->info0 = Get32(entry + WCN_OFF_hal_reo_dest_ring_info0);
        e->mpdu_info0 = Get32(entry + WCN_OFF_hal_reo_dest_ring_rx_mpdu_info + WCN_OFF_rx_mpdu_desc_info0);
        e->msdu_info0 = Get32(entry + WCN_OFF_hal_reo_dest_ring_rx_msdu_info + WCN_OFF_rx_msdu_desc_info0);
        e->buffer_type = (uint8_t)Field(WCN_HAL_REO_DEST_RING_INFO0_BUFFER_TYPE, e->info0);
        e->push_reason = (uint8_t)Field(WCN_HAL_REO_DEST_RING_INFO0_PUSH_REASON, e->info0);
        e->error_code = (uint8_t)Field(WCN_HAL_REO_DEST_RING_INFO0_ERROR_CODE, e->info0);
        e->reo_code = 1;
    } else {
        e->info0 = Get32(entry + WCN_OFF_hal_wbm_release_ring_rx_info0);
        e->mpdu_info0 = Get32(entry + WCN_OFF_hal_wbm_release_ring_rx_rx_mpdu_info + WCN_OFF_rx_mpdu_desc_info0);
        e->msdu_info0 = Get32(entry + WCN_OFF_hal_wbm_release_ring_rx_rx_msdu_info + WCN_OFF_rx_msdu_desc_info0);
        e->src_module = (uint8_t)Field(WCN_HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE, e->info0);
        e->desc_type = (uint8_t)Field(WCN_HAL_WBM_RELEASE_INFO0_DESC_TYPE, e->info0);
        e->cc = (uint8_t)((e->info0 & WCN_HAL_WBM_RELEASE_RX_INFO0_CC_STATUS) != 0);
        if (e->src_module == WCN_HAL_WBM_REL_SRC_MODULE_REO) {
            e->push_reason = (uint8_t)Field(WCN_HAL_WBM_RELEASE_INFO0_REO_PUSH_REASON, e->info0);
            e->error_code = (uint8_t)Field(WCN_HAL_WBM_RELEASE_INFO0_REO_ERROR_CODE, e->info0);
            e->reo_code = 1;
        } else if (e->src_module == WCN_HAL_WBM_REL_SRC_MODULE_RXDMA) {
            e->push_reason = (uint8_t)Field(WCN_HAL_WBM_RELEASE_INFO0_RXDMA_PUSH_REASON, e->info0);
            e->error_code = (uint8_t)Field(WCN_HAL_WBM_RELEASE_INFO0_RXDMA_ERROR_CODE, e->info0);
        }
    }
    e->group_qwz = (uint8_t)((e->mpdu_info0 & WCN_RX_MPDU_DESC_INFO0_DA_MCBC) != 0 ||
                             (e->msdu_info0 & WCN_RX_MSDU_DESC_INFO0_DA_MCBC) != 0);
    e->group_ath12k = (uint8_t)((e->msdu_info0 & WCN_ATH12K_RX_MSDU_DESC_INFO0_DA_MCBC) != 0);
    e->group = (uint8_t)(e->group_qwz || e->group_ath12k);
    e->pn_check_failed = (uint8_t)(e->reo_code && e->push_reason == WCN_HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED &&
                                   e->error_code == WCN_HAL_REO_DEST_RING_ERROR_CODE_PN_CHECK_FAILED);
    return 0;
}

int WcnBaToUs(const uint8_t *frame, size_t bytes, const uint8_t mac[6], const uint8_t bssid[6], uint32_t rx_errors)
{
    return frame && mac && bssid && bytes >= 24 && !rx_errors && !memcmp(frame + 4, mac, 6) &&
           !memcmp(frame + 10, bssid, 6);
}
