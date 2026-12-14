#ifndef WCN_REO_CMD_H
#define WCN_REO_CMD_H
#include <stddef.h>
#include <stdint.h>
#include "reo_regs.h"

/* REO command ring (HAL ring 20, SW -> REO) and REO status ring (ring 21, REO -> SW); design build/notes/reo-cmd.md.
   Both rings are set up since M3b (DpRings in wdi_miniport.c: base 0x28c / 0xa84, head 0x3020 / 0x30a8 in the REO
   block, 256 x 12 and 2048 x 28 words); the command numbers 1..256 are in the entries since then
   (qwz_hal_reo_init_cmd_ring, qwz.c:8008). Not in the driver yet: model tests only (tests/reo.c).
   Commands as qwz builds them: GET_QUEUE_STATS (qwz_hal_reo_cmd_queue_stats, qwz.c:8031), UPDATE_RX_QUEUE
   (qwz_hal_reo_cmd_update_rx_queue, qwz.c:8108) with the flags of qwz_dp_peer_rx_pn_replay_config (23299) and of
   qwz_peer_rx_tid_reo_update (23038). Status: qwz_dp_process_reo_status (16580). Every value from src/reo_regs.h,
   which tools/reo-constants.ps1 writes. */
enum {
    WcnReoCmdBytes = WCN_SIZEOF_hal_tlv_64_hdr + WCN_SIZEOF_hal_reo_get_queue_stats,       /* 48: the ring entry */
    WcnReoCmdWords = WcnReoCmdBytes / 4,
    WcnReoStatusBytes = WCN_SIZEOF_hal_tlv_64_hdr + WCN_SIZEOF_hal_reo_get_queue_stats_status, /* 112 */
    WcnReoStatusWords = WcnReoStatusBytes / 4,
    WcnReoCmdEntries = 256, WcnReoStatusEntries = 2048,   /* DpRings, as qwz DP_REO_CMD/STATUS_RING_SIZE */
    WcnReoQueues = WCN_HAL_DESC_REO_NON_QOS_TID + 1,      /* 17: TID 0..15 and non-QoS */
    WcnReoPendingMax = 32,
    WcnReoBaWindowMax = 64                                /* ADDBA: HT, peers-review conclusion 6 */
};
enum { WcnReoGetQueueStats = 1, WcnReoUpdatePn, WcnReoUpdateBa };   /* what a pending command was */
enum {
    WcnReoStatusOk,        /* a status of a known kind, fields filled */
    WcnReoStatusUnknown,   /* tag we do not read: raw bytes to ETW, the stage stops (CLAUDE.md 5) */
    WcnReoStatusShort,     /* buffer too small */
    WcnReoStatusBadLength  /* TLV length does not match the kind */
};

/* All words little endian, as the card reads them. */
typedef struct {
    uint16_t tag, length, cmd_num, exec_time;
    uint8_t exec_status;                 /* WCN_HAL_REO_EXEC_STATUS_*: 0 success */
    uint32_t timestamp, info0;
    /* GET_QUEUE_STATS_STATUS only */
    uint16_t ssn, cur_idx;
    uint32_t pn[4], enqueue_ts, dequeue_ts, bitmap[9];
    uint32_t mpdu_count, msdu_count, timeout_count, fdtb_count, duplicate_count, fio_count, bar_count;
    uint32_t num_mpdu, num_msdu, total_bytes, late_rx_mpdu, window_jump_2k, info4, looping;
} WcnReoStatus;

typedef struct {
    uint16_t num[WcnReoPendingMax];
    uint8_t kind[WcnReoPendingMax], queue[WcnReoPendingMax];
    unsigned count;
} WcnReoPending;

/* qdesc: address of the REO queue descriptor; below 4 GB here (CLAUDE.md 5), 128-byte aligned. entry: the next free
   entry of the command ring, WcnReoCmdBytes; its command number (written at M3b) is kept. Returns that number, 0 if
   the address or the entry is not usable (nothing is written then). */
unsigned WcnReoCmdQueueStats(uint8_t *entry, uint64_t qdesc, int clear);
/* PN check on (enable) or off, as qwz after INSTALL_KEY of the PTK: PN, PN_SIZE 48, PN_VALID, PN_CHECK, SVLD;
   PN value 0 (the queue starts anew), SSN 0 and not valid. */
unsigned WcnReoCmdUpdatePn(uint8_t *entry, uint64_t qdesc, int enable);
/* ADDBA accepted: window 1..WcnReoBaWindowMax (1 becomes 2 as in qwz), SSN if ssn_valid. */
unsigned WcnReoCmdUpdateBa(uint8_t *entry, uint64_t qdesc, unsigned window, int ssn_valid, unsigned ssn);

/* Source ring, positions in words: free entries for SW (one stays empty), dst ring: next entry or -1. */
unsigned WcnReoSrcFree(uint32_t hp, uint32_t tp, uint32_t ring_words, uint32_t entry_words);
int WcnReoDstNext(uint32_t *tp, uint32_t hp, uint32_t ring_words, uint32_t entry_words);

int WcnReoStatusParse(const uint8_t *entry, size_t bytes, WcnReoStatus *s);

void WcnReoPendingReset(WcnReoPending *p);
/* 0 when full or when the number is already waiting (qwz: EBUSY) */
int WcnReoPendingAdd(WcnReoPending *p, unsigned num, unsigned kind, unsigned queue);
/* 1 and what it was, when num was waiting; it is waiting no more */
int WcnReoPendingTake(WcnReoPending *p, unsigned num, unsigned *kind, unsigned *queue);

const char *WcnReoExecName(unsigned status);

/* M7-1, observation only: the name of any status tag qwz_dp_process_reo_status (qwz.c:16580) reads, "?" otherwise. */
const char *WcnReoStatusTagName(unsigned tag);
/* Entries the card has written to a dst ring whose tp stays 0 (we never move it): hp / entry_words, -1 when hp is
   impossible (not on an entry, or outside the ring); nothing is read through such a pointer (CLAUDE.md 5). */
unsigned WcnReoChunk(unsigned first, unsigned entries, unsigned n);
int WcnReoAvailable(uint32_t hp, uint32_t tp, uint32_t words, uint32_t stride);
int WcnReoDstWritten(uint32_t hp, uint32_t ring_words, uint32_t entry_words);

/* M7-1: Block Ack action frames of the AP, counted and logged, never answered. The fields as net80211 reads them
   (ieee80211_recv_addba_req, ieee80211_input.c:3023; ieee80211_recv_delba). frame: 802.11 management frame from
   its frame control on, 24-byte header (no HT control: order bit is not looked at, the bytes go raw). */
enum {
    WcnBaNone,          /* not an action frame of category Block Ack */
    WcnBaAddbaReq, WcnBaAddbaResp, WcnBaDelba,
    WcnBaOtherAction,   /* category 3, another action code: raw bytes */
    WcnBaShort,         /* category 3, too short for its action: raw bytes */
    WcnBaProtected,     /* protected action frame (no PMF here): raw bytes, nothing read */
    WcnBaKinds
};
typedef struct {
    int kind;
    uint8_t category, action, token, tid, amsdu, policy, initiator;
    uint16_t params, bufsz, timeout, ssn, status, reason;
} WcnBaAction;
int WcnBaParse(const uint8_t *frame, size_t bytes, WcnBaAction *a);
const char *WcnBaName(int kind);
/* 0.7.0.64 (H1): 1 = a Block Ack frame to be served: addr1 = this station, addr2 = the BSSID (MGMT and data path
   alike), no RX error (rx_errors: MGMT_RX status & WcnMgmtRxErrors, 0 on the data path; qwz_mgmt_rx_event drops
   such frames). Anything else is counted and logged only. */
int WcnBaToUs(const uint8_t *frame, size_t bytes, const uint8_t mac[6], const uint8_t bssid[6], uint32_t rx_errors);

/* M7-5 (build/notes/reo-cmd.md, reviewer 13.12): the ADDBA Response of net80211 (ieee80211_recv_addba_req,
   input.c:3023; ieee80211_get_addba_resp, output.c:1986). Window: bufsz when 1..64, else 64 (input.c:3115).
   Response: status 0, token and TID of the request, policy of the request (3117), A-MSDU 1 (3120), bufsz = window,
   timeout of the request (2009); no SSN in it. Header: addr1 = addr3 = BSSID, addr2 = this station, sequence 0 as the
   AUTH frame of M5b (the firmware numbers it). Returns WcnBaRespBytes, 0 for bad input or too little capacity.
   0.7.0.64 (H1): status. Success only for an immediate request (BA_POLICY 1; delayed: input.c:3102-3104 refuses, we
   have no HTCAP_DELAYEDBA): 0 for a delayed one. Another status (WcnBaStatusRefused, input.c:3144-3148): params = TID
   only, timeout 0 (output.c:2003-2011). */
enum { WcnBaRespBytes = 24 + 9, WcnBaStatusSuccess = 0, WcnBaStatusRefused = 37 /* ieee80211.h:1020 */ };
unsigned WcnBaWindow(unsigned bufsz);
size_t WcnBaRespFrame(const uint8_t bssid[6], const uint8_t mac[6], const WcnBaAction *req, uint16_t status,
                      uint8_t *out, size_t capacity);

/* M7-4: an entry of an error ring, only read (the buffer does not come back, tail is not moved). REO2SW0:
   struct hal_reo_dest_ring, push reason and error code from info0 (qwz_hal_desc_reo_parse_err, qwz.c:14729).
   WBM2SW3: struct hal_wbm_release_ring_rx (info0 at the same place in the _cc_ form), the codes of the module
   that released it (qwz_hal_wbm_desc_parse_err, qwz.c:14960). All masks and offsets from src/reo_regs.h. */
enum { WcnErrRingReo, WcnErrRingWbm };
enum { WcnErrEntryBytes = WCN_SIZEOF_hal_reo_dest_ring };
typedef struct {
    uint32_t info0;
    uint8_t buffer_type;                 /* REO2SW0: WCN_HAL_REO_DEST_RING_BUFFER_TYPE_* */
    uint8_t src_module, desc_type, cc;   /* WBM2SW3: WCN_HAL_WBM_REL_SRC_MODULE_*, _DESC_TYPE_*, CC_STATUS */
    uint8_t push_reason, error_code;     /* of REO, or of RXDMA when WBM got it from RXDMA */
    uint8_t reo_code;                    /* error_code is a WCN_HAL_REO_DEST_RING_ERROR_CODE_* */
    uint8_t pn_check_failed;             /* REO, ERR_DETECTED, PN_CHECK_FAILED */
    uint32_t mpdu_info0, msdu_info0;     /* rx_mpdu_desc / rx_msdu_desc info0 of the entry */
    /* DA_MCBC: qwz and ath12k disagree (src/reo_regs.h): qwz RX_MPDU_DESC_INFO0 bit 28 or RX_MSDU_DESC_INFO0 bit 26,
       ath12k RX_MSDU_DESC_INFO0 bit 20 only. Both are read; group: either (a doubt stops the stage, CLAUDE.md 5). */
    uint8_t group_qwz, group_ath12k, group;
} WcnReoErr;
/* 0, or -1 when the entry is shorter than WcnErrEntryBytes or the ring is not one of the two (e zeroed then). */
int WcnReoErrDecode(int ring, const uint8_t *entry, size_t bytes, WcnReoErr *e);
#endif
