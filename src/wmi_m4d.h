#ifndef WCN_WMI_M4D_H
#define WCN_WMI_M4D_H
#include <stddef.h>
#include <stdint.h>

/* M4d1: one passive START_SCAN on one channel (plan steps 18-20). Layouts and constants:
   build/ref-layout-m4d-0.7.0.32.md (qwz = ath12k, diff=0). Values of qwz_wmi_start_scan_init
   (qwz.c:23849-23880) and qwz_scan (qwz.c:24154-24164); no SSID, so PASSIVE. */
enum {
    WcnWmiCmdStartScan = 0x3001,     /* WMI_START_SCAN_CMDID */
    WcnWmiEvScan = 0x3001,           /* WMI_SCAN_EVENTID */
    WcnWmiEvMgmtRx = 0x7001,         /* WMI_MGMT_RX_EVENTID */
    WcnWmiTagStartScan = 0x4D,
    WcnWmiTagScanEvent = 0x24,
    WcnWmiTagMgmtRxHdr = 0x2C,
    WcnWmiTagArrayByte = 0x11,
    WcnWmiTagArrayFixedStruct = 0x13,
    WcnScanId = 0xA000,              /* ATH12K_SCAN_ID */
    WcnScanReqId = 1,
    WcnScanEvStarted = 0x1, WcnScanEvCompleted = 0x2, WcnScanEvBssChannel = 0x4,
    WcnScanEvForeignChan = 0x8, WcnScanEvDequeued = 0x10, WcnScanEvStartFailed = 0x40,
    WcnStartScanCmdBytes = 160,      /* sizeof(wmi_start_scan_cmd) incl. TLV header */
    WcnStartScanMaxChannels = 64,
    /* body for n channels: header + cmd + ARRAY_UINT32 (4 + 4n) + SSIDs (4) + BSSID (12) + IE (4) */
    WcnStartScanFixedBytes = 4 + WcnStartScanCmdBytes + 4 + 4 + 12 + 4,
    WcnMgmtRxHdrBytes = 68,          /* sizeof(wmi_mgmt_rx_hdr) */
    WcnScanEventBytes = 28           /* sizeof(wmi_scan_event) */
};

/* START_SCAN on vdev 0 for n channels (MHz, in the given order); returns
   WcnStartScanFixedBytes + 4 * n, or 0 for n = 0, n > max, a zero frequency or too little capacity. */
size_t WcnM4dStartScanBody(const uint32_t *freq_mhz, unsigned n, uint8_t *out, size_t capacity);

typedef struct {
    uint32_t event_type, reason, channel_freq, scan_req_id, scan_id, vdev_id;
} WcnScanEvent;

typedef struct {
    uint32_t channel, snr, rate, phy_mode, buf_len, status, flags, pdev_id, chan_freq;
    int32_t rssi;
    const uint8_t *frame;            /* 802.11 frame, buf_len bytes inside the event */
    uint16_t fc;                     /* frame control (LE) */
    uint8_t bssid[6];                /* addr3 */
    uint8_t ssid[32];
    uint8_t ssid_len;
    uint8_t has_ssid;                /* beacon / probe response with a valid SSID element */
    uint8_t ssid_conflict;           /* 0.7.0.64 (CR13): two SSID elements that differ; has_ssid is 0 then */
} WcnMgmtRx;

/* Body = WMI event (header word + TLVs). 1 = decoded, 0 = malformed (log raw, do not guess). */
int WcnM4dScanEvent(const uint8_t *body, size_t bytes, WcnScanEvent *ev);
int WcnM4dMgmtRx(const uint8_t *body, size_t bytes, WcnMgmtRx *rx);
#endif
