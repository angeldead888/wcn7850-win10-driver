#ifndef WCN_WMI_M5B_H
#define WCN_WMI_M5B_H
#include <stddef.h>
#include <stdint.h>
#include "wmi_m4d.h"
#include "wmi_m5a.h"

/* M5b: open-system AUTH, ASSOC and VDEV_UP right after qwz_mac_station_add (M5a2).
     net80211 newstate (proto.c:1471-1543): AUTH frame on entering AUTH; ASSOC_REQ after qwz_assoc.
     qwz_mac_mgmt_tx_wmi (qwz.c:23778) -> qwz_wmi_mgmt_send (18247): frame in DMA, at most 64 bytes inline.
     qwz_assoc (24860): VDEV_SET_PARAM SET_HEMU_MODE 0, PEER_ASSOC (new), PEER_ASSOC_CONF within 1 s.
     qwz_run (24937): PEER_ASSOC (not new, AID), CONF, PEER_SET_PARAM MIMO_PS_STATE (HT only), VDEV_UP.
     M5c1 (reviewer): PEER_SET_PARAM AUTHORIZE 1 after VDEV_UP, the command of qwz.c:878. qwz itself sends it
       only after the 4-way handshake, for an open network it never does.
   Layouts and constants: build/ref-layout-m5b-0.7.0.36.md. */
enum {
    WcnWmiCmdVdevUp = 0x5005,            /* WMI_VDEV_UP_CMDID */
    WcnWmiCmdPeerAssoc = 0x6005,         /* WMI_PEER_ASSOC_CMDID */
    WcnWmiCmdInstallKey = 0x5009,        /* WMI_VDEV_INSTALL_KEY_CMDID; M6: never sent yet */
    WcnInstallKeyCmdBytes = 104,         /* sizeof(wmi_vdev_install_key_cmd): the key follows in a TLV of its own */
    WcnWmiCmdMgmtTxSend = 0x7008,        /* WMI_MGMT_TX_SEND_CMDID */
    WcnWmiEvPeerAssocConf = 0x6006,      /* WMI_PEER_ASSOC_CONF_EVENTID */
    WcnWmiEvMgmtTxCompl = 0x7006,        /* WMI_MGMT_TX_COMPLETION_EVENTID */
    WcnWmiTagVdevUp = 0x5C, WcnWmiTagPeerAssoc = 0x65, WcnWmiTagVhtRates = 0x66,
    WcnWmiTagMgmtTxSend = 0x1A6, WcnWmiTagMgmtTxCompl = 0x1A7, WcnWmiTagPeerAssocConf = 0x1B2,
    WcnVdevParamHemuMode = 0x8002,        /* WMI_VDEV_PARAM_SET_HEMU_MODE */
    WcnPeerParamMimoPs = 0x1,            /* WMI_PEER_MIMO_PS_STATE */
    WcnPeerParamAuthorize = 0x3,         /* WMI_PEER_AUTHORIZE */
    WcnPeerFlagAuth = 0x1, WcnPeerFlagQos = 0x2, WcnPeerFlagNeedPtk = 0x4,   /* WMI_PEER_NEED_PTK_4_WAY */
    WcnPeerFlagHt = 0x1000, WcnPeerFlag40 = 0x2000,
    WcnPeerFlagStbc = 0x8000, WcnPeerFlagLdpc = 0x10000,
    WcnRcDs = 0x1, WcnRcCw40 = 0x2, WcnRcSgi = 0x4, WcnRcHt = 0x8, WcnRcTxStbc = 0x20, WcnRcRxStbcShift = 6,
    WcnRcTs = 0x200,
    WcnPeerAssocCmdBytes = 248,          /* sizeof(wmi_peer_assoc_complete_cmd) incl. TLV header */
    WcnVhtRateSetBytes = 24,
    WcnVdevUpBodyBytes = 4 + 36,
    WcnMgmtSendDownload = 64,            /* WMI_MGMT_SEND_DOWNLD_LEN */
    WcnMgmtRxErrors = 0x01 | 0x08 | 0x10 | 0x20,   /* CRC, DECRYPT, MIC, KEY_CACHE_MISS (qwz.c:11880) */
    WcnM5bAuthBytes = 30,
    WcnM5bFrameMax = 256,
    WcnM5bSteps = 8
};

/* Steps; after each one WcnM5bWaitFor says what the driver waits for. */
enum { WcnM5bStepAuth, WcnM5bStepHemu, WcnM5bStepPeerAssoc, WcnM5bStepAssocReq, WcnM5bStepPeerAssocRun,
       WcnM5bStepSmps, WcnM5bStepVdevUp, WcnM5bStepAuthorize };
enum { WcnM5bWaitNone, WcnM5bWaitFrame, WcnM5bWaitConf };

/* Received management frame that matters to the STA (from this BSSID). */
enum { WcnM5bNotOurs, WcnM5bAuthResp, WcnM5bAssocResp, WcnM5bDeauth, WcnM5bShort };

typedef struct {
    int kind;
    uint16_t algo, seq, status, capinfo, aid, reason;   /* aid: raw field of the frame */
} WcnM5bRx;

typedef struct {
    uint16_t capinfo, aid;               /* aid: without the two top bits; 0 before the assoc response */
    int rsn;                             /* M6: WPA2, the 4-way handshake is still to come */
    int ht;                              /* IEEE80211_NODE_HT */
    uint16_t htcaps;
    uint8_t ampdu, rxmcs[10], htop0;
    uint8_t rates[WcnRateMaxSize], nrates;
    uint32_t phymode;
} WcnM5bPeer;

typedef struct { uint32_t desc_id, status, pdev_id, ppdu_id, ack_rssi; } WcnMgmtTxCompl;

size_t WcnM5bAuthFrame(const uint8_t bssid[6], const uint8_t mac[6], uint8_t *out, size_t capacity);
/* Rates: the negotiated ni_rates. HT capabilities as if_qwz_pci.c:988-997 and qwz.c:21679-21686. */
size_t WcnM5bAssocFrame(const WcnBss *bss, const WcnM5aDecision *d, const uint8_t mac[6], uint32_t rx_chains,
                        uint8_t *out, size_t capacity);
size_t WcnM5bMgmtSendBody(uint32_t vdev, uint32_t desc_id, uint64_t paddr, const uint8_t *frame,
                          size_t frame_bytes, uint8_t *out, size_t capacity);
/* Peer before the association response (join_bss: abg mode, no HT) and after it; the second returns
   0 if the response cannot be used (no rates element, no common rate, broken length). */
void WcnM5bPeerBefore(const WcnBss *bss, const WcnM5aDecision *d, WcnM5bPeer *p);
int WcnM5bPeerAfter(const WcnBss *bss, const uint8_t *frame, size_t bytes, uint32_t rx_chains, WcnM5bPeer *p);
size_t WcnM5bPeerAssocBody(uint32_t vdev, const uint8_t mac[6], const WcnM5bPeer *p, int new_assoc,
                           uint32_t rx_chains, uint8_t *out, size_t capacity);
uint32_t WcnM5bSmpsValue(uint16_t htcaps);
size_t WcnM5bVdevUpBody(uint32_t vdev, uint32_t aid, const uint8_t bssid[6], uint8_t *out, size_t capacity);
/* M6: how many bytes of a WMI command body may be logged: an INSTALL_KEY without its key. */
size_t WcnWmiLoggedBytes(const uint8_t *body, size_t bytes);
const char *WcnM5bStepName(unsigned step);
unsigned WcnM5bWaitFor(unsigned step);
void WcnM5bClassify(const uint8_t *frame, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6], WcnM5bRx *rx);
/* 1 = decoded, 0 = malformed (raw bytes are logged by the caller). */
int WcnM5bTxCompl(const uint8_t *body, size_t bytes, WcnMgmtTxCompl *c);
int WcnM5bAssocConf(const uint8_t *body, size_t bytes, uint32_t *vdev, uint8_t mac[6]);
#endif
