#ifndef WCN_WMI_M5A_H
#define WCN_WMI_M5A_H
#include <stddef.h>
#include <stdint.h>
#include "wmi_tags.h"   /* WcnWmiCmdVdevSetParam, WcnWmiTagChannel/ArrayStruct/VdevSetParam */

/* M5a1: choice of the BSS from the M4d2 scan and the first half of qwz_auth (qwz.c:24367-24423):
   BEACON_INTERVAL -> mgmt rate (24327-24364) -> VDEV_START (21907-22042, 18610-18699, 18523-18573)
   -> VDEV_START_RESP (setup_sync 21832, 1 s) -> mgmt rate again. Layouts and constants:
   build/ref-layout-m5a1-0.7.0.34.md (qwz = ath12k except sizeof resp event: qwz 36, ath12k 40).
   net80211 logic (beacon parse, rates, ERP, HT): build/reference-notes.md, section M5a. */
enum {
    WcnWmiCmdVdevStart = 0x5003,     /* WMI_VDEV_START_REQUEST_CMDID */
    WcnWmiEvVdevStartResp = 0x5001,  /* WMI_VDEV_START_RESP_EVENTID */
    WcnWmiTagVdevStartCmd = 0x58, WcnWmiTagVdevStartResp = 0x28,
    WcnVdevParamBeaconInterval = 0x3, WcnVdevParamMgmtRate = 0x19, WcnVdevParamBeaconRate = 0x5E,
    WcnVdevStartLdpcRx = 0x8,        /* WMI_VDEV_START_LDPC_RX_ENABLED */
    WcnVdevFlagsNonMbssidAp = 0x1,   /* WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP (qwzreg.h only) */
    WcnMode11A = 0, WcnMode11G = 1, WcnMode11B = 2, WcnMode11NaHt20 = 4, WcnMode11NgHt20 = 5,
    WcnMode11NaHt40 = 6, WcnMode11NgHt40 = 7,
    WcnM5aChanPassive = 0x80, WcnChanInfoAllowHt = 0x800,   /* WMI_CHAN_INFO_PASSIVE (= WcnChanInfoPassive) */
    WcnVdevStartCmdBytes = 116, WcnChannelBytes = 28,
    WcnVdevStartBodyBytes = 4 + WcnVdevStartCmdBytes + WcnChannelBytes + 4,
    WcnVdevSetParamBodyBytes = 4 + 16,
    WcnVdevStartRespBytes = 36,      /* qwz struct; ath12k adds max_allowed_tx_power at 36 */
    WcnM5aBeaconInterval = 100,      /* ic_lintval (net80211 ieee80211.c:188) */
    WcnM5aDtimPeriod = 1,            /* ic_dtim_period (ieee80211.c:190) */
    WcnM5aMaxPower = 20,             /* qwz.c:21955-21957 */
    WcnRateMaxSize = 15,             /* IEEE80211_RATE_MAXSIZE */
    WcnM5aSteps = 6
};

/* net80211 phy modes used by ieee80211_node_abg_mode. */
enum { WcnAbg11A = 1, WcnAbg11B = 2, WcnAbg11G = 3 };

/* Rejection codes of WcnM5aParseBss (ieee80211_recv_probe_resp, input.c:1674-1909). */
enum {
    WcnBssOk = 0, WcnBssNotBeacon, WcnBssShort, WcnBssNoRates, WcnBssNoSsid, WcnBssBadChannel,
    WcnBssChanMismatch, WcnBssSsidConflict   /* 0.7.0.64 (CR13): two SSID elements that differ */
};

typedef struct {
    uint8_t bssid[6];                /* addr3 */
    uint8_t ssid[32];
    uint8_t ssid_len;
    uint8_t chan;                    /* DS params / HT op primary channel (last wins), else event channel */
    uint32_t freq;                   /* ieee80211_ieee2mhz(chan) */
    uint16_t bintval, capinfo;
    uint8_t rates[WcnRateMaxSize];   /* ieee80211_setup_rates: IE 1 then IE 50, at most 15 */
    uint8_t nrates;
    uint8_t rates_ie[16], rates_ie_len;   /* raw IE 1 payload (<= 15 bytes after the check) */
    uint8_t xrates_ie[255], xrates_ie_len, has_xrates;
    uint8_t htcap[26], htcap_len, has_htcap;   /* has_htcap: setup_htcaps accepted (len 26) */
    uint8_t htop[22], htop_len, has_htop;      /* has_htop: setup_htop accepted (len 22) */
    uint8_t erp, has_erp;
    uint8_t rsn_ie[2 + 255];         /* M6: the whole RSN element, id and length included; rsn_bytes 0 = none */
    uint16_t rsn_bytes;
    uint8_t has_wmm;                 /* EDCA (12) or WMM parameter element: IEEE80211_NODE_QOS */
} WcnBss;

typedef struct {
    uint8_t chan, is_2g, supports_ht, chan40, sco, node_erp, allow_ht, passive;
    uint8_t htop0;                   /* ni_htop0 after the 40 MHz centre check */
    uint32_t mode, mhz, freq1, info;
    unsigned abg_mode;
    uint8_t rates[WcnRateMaxSize], nrates;   /* ni_rates after ieee80211_fix_rate in join_bss */
    unsigned min_basic;              /* ieee80211_min_basic_rate, 500 kbit/s units */
    unsigned preamble;               /* WMI_RATE_PREAMBLE_CCK 1 / OFDM 0 */
    int32_t hw_rate_code;            /* -1: qwz_mac_get_rate_hw_value has no code, no rate commands */
    uint8_t cck_long_preamble;       /* min basic 2, 5.5 or 11 Mbit/s: long preamble chosen (answer to proposal 2) */
} WcnM5aDecision;

typedef struct {
    uint32_t vdev_id, requestor_id, resp_type, status, chain_mask, smps_mode, mac_id;
    uint32_t cfgd_tx_streams, cfgd_rx_streams;
    size_t tlv_bytes;
    size_t tail_offset;              /* body offset of the TLV bytes beyond 36 (tlv_bytes - 36 of them) */
} WcnVdevStartResp;

/* Parses a beacon / probe response (24-byte header + fixed fields + IEs) received on chan_freq. */
int WcnM5aParseBss(const uint8_t *frame, size_t bytes, uint32_t chan_freq, WcnBss *bss);
/* Channel mode and mgmt rate exactly as qwz with net80211 (see the notes). */
void WcnM5aDecide(const WcnBss *bss, WcnM5aDecision *d);
const char *WcnM5aModeName(uint32_t mode);
/* WMI command bodies (header word + TLVs); 0 for too little capacity. */
size_t WcnM5aSetParamBody(uint32_t vdev, uint32_t param, uint32_t value, uint8_t *out, size_t capacity);
size_t WcnM5aVdevStartBody(const WcnM5aDecision *d, uint32_t tx_streams, uint32_t rx_streams, int mbss,
                           uint8_t *out, size_t capacity);
/* Step order of qwz_auth up to and including the second recalculate_mgmt_rate. */
typedef struct { const char *name; } WcnM5aStep;
extern const WcnM5aStep WcnM5aSequence[WcnM5aSteps];
enum { WcnM5aStepVdevStart = 3 };
/* Body of step index for this decision; 0 if the step is skipped (no hw rate code) or on error. */
size_t WcnM5aStepBody(unsigned index, const WcnM5aDecision *d, const WcnBss *bss, uint32_t tx_streams,
                      uint32_t rx_streams, int mbss, uint8_t *out, size_t capacity);
/* VDEV_START_RESP event body: 1 = first 36 TLV bytes decoded as qwz (rest raw from tail_offset),
   -1 = the TLV is shorter than 36 bytes (error, stage stops), 0 = no such TLV / broken TLV stream. */
int WcnM5aVdevStartResp(const uint8_t *body, size_t bytes, WcnVdevStartResp *resp);
#endif
