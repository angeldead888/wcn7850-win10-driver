#ifndef WCN_WMI_M7_H
#define WCN_WMI_M7_H
#include <stddef.h>
#include <stdint.h>

/* M7-3: orderly station disconnect at the end of the window, ath12k order without VDEV_DELETE
   (build/notes/wmi-mgmt.md, 12.12, reviewer):
     1 data sends stopped, TCL completions <= 500 ms;
     2 DEAUTH reason 3 (IEEE80211_REASON_AUTH_LEAVE) via WMI MGMT_TX_SEND, MGMT_TX_COMPLETION <= 1 s;
     3 PEER_DELETE (qwz_wmi_send_peer_delete_cmd, qwz.c:17553) -> HTT PEER_UNMAP <= 3 s (qwz_peer_unmap_event,
       peer id only) -> PEER_DELETE_RESP <= 3 s (qwz_pull_peer_del_resp_ev 10484: vdev, MAC);
     4 VDEV_DOWN (qwz_wmi_vdev_down 18489, nothing awaited), VDEV_STOP (18576) -> VDEV_STOPPED <= 1 s
       (qwz_pull_vdev_stopped_param_tlv 10626: vdev).
   Layouts and constants: build/ref-layout-m7-0.7.0.53.md (qwz and ath12k agree). */
enum {
    WcnWmiCmdPeerDelete = 0x6002,        /* WMI_PEER_DELETE_CMDID */
    WcnWmiCmdVdevStop = 0x5006,          /* WMI_VDEV_STOP_CMDID */
    WcnWmiCmdVdevDown = 0x5007,          /* WMI_VDEV_DOWN_CMDID */
    WcnWmiEvVdevStopped = 0x5002,        /* WMI_VDEV_STOPPED_EVENTID */
    WcnWmiEvPeerDeleteResp = 0x6007,     /* WMI_PEER_DELETE_RESP_EVENTID */
    WcnWmiTagPeerDelete = 0x62, WcnWmiTagVdevStop = 0x5D, WcnWmiTagVdevDown = 0x5E,
    WcnWmiTagVdevStopped = 0x29, WcnWmiTagPeerDeleteResp = 0x1C3,
    WcnPeerDeleteBodyBytes = 4 + 16,     /* sizeof(wmi_peer_delete_cmd) 16 */
    WcnVdevDownBodyBytes = 4 + 8,        /* sizeof(wmi_vdev_down_cmd) 8 */
    WcnVdevStopBodyBytes = 4 + 8,        /* sizeof(wmi_vdev_stop_cmd) 8 */
    WcnVdevStoppedBytes = 4,             /* sizeof(wmi_vdev_stopped_event) */
    WcnPeerDeleteRespBytes = 12,         /* sizeof(wmi_peer_delete_resp_event) */
    WcnHttPeerUnmapBytes = 12,           /* sizeof(htt_t2h_peer_unmap_event) */
    WcnM7DeauthBytes = 26,               /* 24-byte header + reason */
    WcnM7ReasonAuthLeave = 3             /* IEEE80211_REASON_AUTH_LEAVE (net80211-ieee80211.h:965) */
};

/* HTT PEER_UNMAP / PEER_UNMAP2: info type[7:0], vdev[15:8], peer id[31:16]; MAC low 32 bits, info1 MAC high 16. */
typedef struct {
    uint32_t type, vdev_id, peer_id;
    uint8_t mac[6];
} WcnPeerUnmap;

/* WMI command bodies (header word + TLV); 0 for bad input or too little capacity. */
size_t WcnM7PeerDeleteBody(uint32_t vdev, const uint8_t mac[6], uint8_t *out, size_t capacity);
size_t WcnM7VdevDownBody(uint32_t vdev, uint8_t *out, size_t capacity);
size_t WcnM7VdevStopBody(uint32_t vdev, uint8_t *out, size_t capacity);
/* DEAUTH from this station to the BSSID (addr1 = addr3 = bssid), sequence 0 as the AUTH frame of M5b. */
size_t WcnM7DeauthFrame(const uint8_t bssid[6], const uint8_t mac[6], unsigned reason, uint8_t *out, size_t capacity);
/* Event bodies as WMI delivers them (header word first): 1 decoded, 0 TLV missing or short. */
int WcnM7VdevStopped(const uint8_t *body, size_t bytes, uint32_t *vdev);
int WcnM7PeerDeleteResp(const uint8_t *body, size_t bytes, uint32_t *vdev, uint8_t mac[6]);
/* HTT T2H body: 1 PEER_UNMAP / PEER_UNMAP2, 0 another type, -1 an unmap shorter than 12 bytes. */
int WcnM7PeerUnmap(const uint8_t *body, size_t bytes, WcnPeerUnmap *u);
#endif
