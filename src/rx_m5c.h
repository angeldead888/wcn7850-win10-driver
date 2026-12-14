#ifndef WCN_RX_M5C_H
#define WCN_RX_M5C_H
#include <stddef.h>
#include <stdint.h>

/* M5c1: data receive through the REO destination rings (qwz_dp_process_rx, qwz.c:15807-15942;
   qwz_dp_rx_process_msdu, 15599-15683; hal_rx_desc_wcn7850 accessors, 1242-1454).
   M5c2 gives every consumed buffer back on rx_refill_buf.
   Layouts: build/ref-layout-m5c1-0.7.0.38.md (qwz = ath12k). */
enum {
    WcnReoEntryBytes = 32,               /* struct hal_reo_dest_ring */
    WcnReoPushRouting = 1,               /* HAL_REO_DEST_RING_PUSH_REASON_ROUTING_INSTRUCTION */
    /* hal_rx_desc_wcn7850: msdu_end at 8, mpdu_start at 152, payload at 400 */
    WcnRxDescBytes = 400,
    WcnRxMsduEnd = 8, WcnRxMpduStart = 152,
    WcnRxInfo5 = WcnRxMsduEnd + 42, WcnRxInfo10 = WcnRxMsduEnd + 72, WcnRxInfo11 = WcnRxMsduEnd + 76,
    WcnRxPhyMeta = WcnRxMsduEnd + 100, WcnRxInfo13 = WcnRxMsduEnd + 120, WcnRxInfo14 = WcnRxMsduEnd + 124,
    WcnRxInfo2 = WcnRxMpduStart + 28, WcnRxSwPeer = WcnRxMpduStart + 42, WcnRxInfo4 = WcnRxMpduStart + 44,
    WcnRxFrameCtl = WcnRxMpduStart + 56, WcnRxAddr1 = WcnRxMpduStart + 60, WcnRxAddr2 = WcnRxMpduStart + 66,
    WcnRxAddr3 = WcnRxMpduStart + 72,
    WcnRxQosCtrlValid = 0x80,            /* RX_MPDU_START_INFO4_MPDU_QOS_CTRL_VALID (build/ref-layout-m7-0.7.0.53.md) */
    WcnRxDecapRaw = 0, WcnRxDecapNativeWifi = 1, WcnRxDecapEthernet = 2,
    WcnRxPktHdr = 272,                   /* rx_pkt_hdr_tlv: the first bytes of the frame, not logged (M6) */
    WcnRxRawBytes = 128
};

/* RX_DESC_DECRYPT_STATUS_CODE_* */
enum { WcnRxDecryptOk, WcnRxDecryptOpen, WcnRxDecryptData, WcnRxDecryptKey, WcnRxDecryptPeer, WcnRxDecryptOther };

/* HAL_RX_MPDU_ERR_* */
enum { WcnRxErrFcs = 1, WcnRxErrDecrypt = 2, WcnRxErrMic = 4, WcnRxErrAmsdu = 8, WcnRxErrOverflow = 16,
       WcnRxErrMsduLen = 32, WcnRxErrMpduLen = 64 };

enum {
    WcnRxDataFromAp,      /* data MSDU, transmitter = BSSID, from DS */
    WcnRxDataOther,       /* data MSDU of another transmitter */
    WcnRxNull,            /* no-data subtype */
    WcnRxNotData,         /* 802.11 frame of another type */
    WcnRxInternal,        /* fc_valid 0 or addr1 ..:84:e1: firmware message, dropped by qwz */
    WcnRxForeign,         /* unicast to another station, dropped by qwz */
    WcnRxFirstError,
    WcnRxNotDone = WcnRxFirstError, /* msdu_done clear */
    WcnRxBadLength,       /* descriptor + pad + MSDU longer than the buffer, or shorter than its header */
    WcnRxDescError,       /* error bits in msdu_end */
    WcnRxBadDecap,        /* decap format 3 or Ethernet, not what the vdev was set to */
    WcnRxMismatch,        /* 802.11 header in the payload differs from mpdu_start: wrong offset */
    WcnRxKinds
};

typedef struct {
    uint64_t paddr, va;
    uint32_t cookie, info0, msdu_info, meta;
    uint8_t rbm, push_reason, error_code, link_desc, first, last, continuation;
    uint16_t peer_id;
} WcnReoEntry;

typedef struct {
    int kind;
    uint16_t msdu_len, ethertype, fc, seq, sw_peer_id;
    uint8_t pad, decap, fc_valid, tid, errors, first, last;
    uint8_t decrypt;                     /* msdu_end info14[12:10], WcnRxDecrypt* */
    uint32_t phy_meta, offset, payload;  /* offsets in the buffer: frame, and data after LLC/SNAP (0 = none) */
    /* M7-4: frame control of mpdu_start (fc above is the decapped header once there is one) and QOS_CTRL_VALID */
    uint16_t mpdu_fc;
    uint8_t qos_valid;
    uint8_t dst[6], src[6], addr2[6];
} WcnRxFrame;

/* M5c3: native wifi MSDU -> Ethernet II. The header length follows the frame control of the decapped header, as in
   ath12k_dp_rx_h_undecap_nwifi (ieee80211_hdrlen, at most DP_MAX_NWIFI_HDR_LEN = 30) and qwz_dp_rx_h_undecap_nwifi.
   build/ref-layout-m5c3-0.7.0.41.md */
enum { WcnRxNwifiHeaderMax = 30, WcnEthHeader = 14, WcnEthMax = 1514 };
enum {
    WcnEthOk,
    WcnEthNotData,        /* not a good native wifi data MSDU from our AP */
    WcnEthHeaderBad,      /* 4-address, or longer than WcnRxNwifiHeaderMax */
    WcnEthProtected,      /* encrypted: the network is open, or the card did not decrypt it */
    WcnEthNoSnap,         /* no RFC 1042 / bridge tunnel header or a length instead of an ethertype */
    WcnEthTooLong,
    WcnEthEcho,           /* our own group frame repeated by the AP: SA = our MAC */
    WcnEthOpen,           /* WPA2 network: not encrypted and not EAPOL */
    WcnEthUnknown,        /* WPA2 network: decrypted, but no LLC/SNAP where it can be. Reviewer: stop */
    WcnEthKinds
};
/* 802.11 header length by the frame control (2 bytes, as in the frame). */
unsigned WcnRxHeaderBytes(const uint8_t *fc);
/* M6: how many bytes of the frame in the buffer (at f->offset) may be logged: headers and LLC/SNAP, so that an EAPOL
   nonce or MIC never gets into a trace. */
unsigned WcnRxLoggedBytes(const uint8_t *frame, const WcnRxFrame *f);
/* f: from WcnRxDecode of the same buffer, kind DataFromAp. Returns WcnEth*, *length is set when WcnEthOk. */
int WcnRxToEthernet(const uint8_t *buffer, size_t bytes, const WcnRxFrame *f, const uint8_t mac[6],
                    uint8_t *out, size_t capacity, size_t *length);

/* M6 step 3, WPA2 network (build/m6-plan.md, 4, rule c): a frame that the card decrypted, or an open EAPOL frame.
   *llc: where LLC/SNAP was found after the 802.11 header, 0 or 8 (CCMP header left in the frame), -1 = not looked for
   or not found. qwz expects 8 for group frames, ath12k 0 for all. */
int WcnRxToEthernetRsn(const uint8_t *buffer, size_t bytes, const WcnRxFrame *f, const uint8_t mac[6],
                       uint8_t *out, size_t capacity, size_t *length, int *llc);

void WcnReoDecode(const uint8_t entry[WcnReoEntryBytes], WcnReoEntry *e);
/* Index of the posted buffer for a refill cookie (WcnRefillCookie), or -1. */
int WcnRxBufferIndex(uint32_t cookie);
void WcnRxDecode(const uint8_t *buffer, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6], WcnRxFrame *f);
const char *WcnRxKindName(int kind);
#endif
