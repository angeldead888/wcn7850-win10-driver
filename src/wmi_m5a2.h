#ifndef WCN_WMI_M5A2_H
#define WCN_WMI_M5A2_H
#include <stddef.h>
#include <stdint.h>

/* M5a2: qwz_mac_station_add (qwz.c:23736-23772) right after the second mgmt rate of qwz_auth (24416-24419):
     qwz_peer_create (22648-22692): PEER_CREATE (17491-17545, trailing ARRAY_STRUCT + MLO_PEER_CREATE_PARAMS,
       flags 0) and wait up to 3 s for HTT PEER_MAP / PEER_MAP2 (13169-13193, qwz_peer_map_event 13060-13096);
     qwz_dp_peer_setup (23233-23268): PEER_SET_PARAM DEFAULT_ROUTING = DP_RX_HASH_ENABLE | (reo_dest << 1),
       reo_dest = pdev_dp.mac_id (never assigned, 0) + 1; then for tid 0..16 qwz_peer_rx_tid_setup
       (23099-23198, ba_win_sz 1, ssn 0, PN none): REO queue descriptor (qwz_hal_reo_qdesc_setup 22761-22836,
       size 22729-22748, HAL_LINK_DESC_ALIGN 128) and PEER_REORDER_QUEUE_SETUP (23922-23966, valid 1, size 1);
     qwz_peer_rx_frag_setup (23201-23231): no message.
   Layouts and constants: build/ref-layout-m5a2-0.7.0.35.md. */
enum {
    WcnWmiCmdPeerCreate = 0x6001,        /* WMI_PEER_CREATE_CMDID */
    WcnWmiCmdPeerSetParam = 0x6004,      /* WMI_PEER_SET_PARAM_CMDID */
    WcnWmiCmdPeerReorderSetup = 0x6013,  /* WMI_PEER_REORDER_QUEUE_SETUP_CMDID */
    WcnWmiTagPeerCreateCmd = 0x61, WcnWmiTagMloPeerCreate = 0x3D5, WcnWmiTagPeerSetParam = 0x64,
    WcnWmiTagReorderQueueSetup = 0x225,
    WcnPeerTypeDefault = 0,              /* WMI_PEER_TYPE_DEFAULT */
    WcnPeerSetDefaultRouting = 0x13,     /* WMI_PEER_SET_DEFAULT_ROUTING */
    WcnDpRxHashEnable = 1,               /* DP_RX_HASH_ENABLE */
    WcnM5a2DefaultRouting = WcnDpRxHashEnable | ((0 + 1) << 1),
    WcnPeerCreateBodyBytes = 4 + 20 + 4 + 8,
    WcnPeerSetParamBodyBytes = 4 + 24,
    WcnReorderSetupBodyBytes = 4 + 40,
    /* HTT T2H */
    WcnHttT2hPeerMap = 0x3, WcnHttT2hPeerUnmap = 0x4, WcnHttT2hPeerMap2 = 0x1E, WcnHttT2hPeerUnmap2 = 0x1F,
    /* REO queue descriptor (hal_rx_reo_queue 128 bytes + hal_rx_reo_queue_ext 128 bytes each) */
    WcnReoNonQosTid = 16,                /* HAL_DESC_REO_NON_QOS_TID */
    WcnReoTids = WcnReoNonQosTid + 1,
    WcnReoQueueBytes = 128, WcnReoQueueExtBytes = 128,
    WcnReoDescAlign = 128,               /* HAL_LINK_DESC_ALIGN */
    WcnDpBaWinSzMax = 256,               /* DP_BA_WIN_SZ_MAX in qwzvar.h (ath12k: 1024, same 3 ext descriptors) */
    WcnReoQosBytes = WcnReoQueueBytes + 3 * WcnReoQueueExtBytes,
    WcnReoBlockBytes = WcnReoNonQosTid * WcnReoQosBytes + WcnReoQueueBytes,
    WcnM5a2Steps = 2 + WcnReoTids        /* PEER_CREATE, DEFAULT_ROUTING, 17 x REORDER_QUEUE_SETUP */
};

typedef struct {
    uint32_t type;                       /* 0x3 or 0x1E */
    uint32_t vdev_id, peer_id, hw_peer_id, ast_hash;
    uint8_t mac[6];
} WcnPeerMap;

/* WMI command bodies (header word + TLVs); 0 for too little capacity. */
size_t WcnM5a2PeerCreateBody(uint32_t vdev, const uint8_t mac[6], uint8_t *out, size_t capacity);
size_t WcnM5a2PeerSetParamBody(uint32_t vdev, const uint8_t mac[6], uint32_t param, uint32_t value,
                               uint8_t *out, size_t capacity);
size_t WcnM5a2ReorderSetupBody(uint32_t vdev, const uint8_t mac[6], unsigned tid, uint64_t paddr,
                               uint32_t ba_valid, uint32_t ba_size, uint8_t *out, size_t capacity);
/* qwz_hal_reo_qdesc_size and the offset of a tid inside the one block that holds all 17 descriptors. */
uint32_t WcnM5a2QdescSize(uint32_t ba_window_size, unsigned tid);
uint32_t WcnM5a2QdescOffset(unsigned tid);
/* qwz_hal_reo_qdesc_setup with PN type none; out must hold WcnM5a2QdescSize(DP_BA_WIN_SZ_MAX or ba, tid). */
void WcnM5a2QdescSetup(uint8_t *out, unsigned tid, uint32_t ba_window_size, uint32_t start_seq);
/* qwz_tid_to_ac: EDCA_AC_BE 0, BK 1, VI 2, VO 3. */
unsigned WcnM5a2TidToAc(unsigned tid);
/* Step body: 0 PEER_CREATE, 1 DEFAULT_ROUTING, 2 + tid REORDER_QUEUE_SETUP (qdesc_dma = block address). */
size_t WcnM5a2StepBody(unsigned index, const uint8_t bssid[6], uint32_t qdesc_dma, uint8_t *out, size_t capacity);
const char *WcnM5a2StepName(unsigned index);
/* HTT T2H PEER_MAP / PEER_MAP2: 1 = decoded, 0 = other type, -1 = map type but too short. */
int WcnM5a2PeerMap(const uint8_t *body, size_t bytes, WcnPeerMap *map);
#endif
