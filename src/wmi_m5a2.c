#include "wmi_m5a2.h"
#include "wmi_tags.h"   /* WcnWmiTagArrayStruct */
#include <string.h>

/* REO descriptor header (qwz_hal_reo_set_desc_hdr, qwz.c:22751-22758; masks qwzreg.h:9872-9874). */
enum {
    ReoOwned = 4, ReoQueueDesc = 8, ReoQueueExtDesc = 9,
    ReoMagic0 = 0xDDBEEF, ReoMagic1 = 0xADBEEF, ReoMagic2 = 0xBDBEEF, ReoMagic3 = 0xCDBEEF
};
/* hal_rx_reo_queue fields written by the host (qwzreg.h:9928-9948); offsets 0/4/8/12 equal in ath12k. */
#define REO_INFO0_VLD              0x00000001u
#define REO_INFO0_ASSOC_LNK_SHIFT  1
#define REO_INFO0_AC_SHIFT         5
#define REO_INFO0_RETRY            0x00000100u
#define REO_INFO0_BA_SHIFT         11
#define REO_INFO0_BA_MASK          0x001FF800u
#define REO_INFO0_IGNORE_AMPDU     0x08000000u
#define REO_INFO1_SSN_SHIFT        1
#define REO_INFO1_SSN_MASK         0x00001FFEu

static void Put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void Tlv(uint8_t *p, unsigned tag, unsigned length)
{
    Put32(p, (uint32_t)tag << 16 | length);
}

/* qwz_wmi_send_peer_create_cmd (qwz.c:17491-17545). */
size_t WcnM5a2PeerCreateBody(uint32_t vdev, const uint8_t mac[6], uint8_t *out, size_t capacity)
{
    if (!mac || !out || capacity < WcnPeerCreateBodyBytes) return 0;
    memset(out, 0, WcnPeerCreateBodyBytes);
    Put32(out, WcnWmiCmdPeerCreate);
    Tlv(out + 4, WcnWmiTagPeerCreateCmd, 16);
    Put32(out + 8, vdev);
    memcpy(out + 12, mac, 6);                         /* wmi_mac_addr, 8 bytes */
    Put32(out + 20, WcnPeerTypeDefault);
    Tlv(out + 24, WcnWmiTagArrayStruct, 8);           /* sizeof(wmi_peer_create_mlo_params) */
    Tlv(out + 28, WcnWmiTagMloPeerCreate, 4);
    Put32(out + 32, 0);                               /* flags: MLO disabled */
    return WcnPeerCreateBodyBytes;
}

/* qwz_wmi_set_peer_param (qwz.c:23883-23919). */
size_t WcnM5a2PeerSetParamBody(uint32_t vdev, const uint8_t mac[6], uint32_t param, uint32_t value,
                               uint8_t *out, size_t capacity)
{
    if (!mac || !out || capacity < WcnPeerSetParamBodyBytes) return 0;
    memset(out, 0, WcnPeerSetParamBodyBytes);
    Put32(out, WcnWmiCmdPeerSetParam);
    Tlv(out + 4, WcnWmiTagPeerSetParam, 20);
    Put32(out + 8, vdev);
    memcpy(out + 12, mac, 6);
    Put32(out + 20, param);
    Put32(out + 24, value);
    return WcnPeerSetParamBodyBytes;
}

/* qwz_wmi_peer_rx_reorder_queue_setup (qwz.c:23922-23966). */
size_t WcnM5a2ReorderSetupBody(uint32_t vdev, const uint8_t mac[6], unsigned tid, uint64_t paddr,
                               uint32_t ba_valid, uint32_t ba_size, uint8_t *out, size_t capacity)
{
    if (!mac || !out || capacity < WcnReorderSetupBodyBytes) return 0;
    memset(out, 0, WcnReorderSetupBodyBytes);
    Put32(out, WcnWmiCmdPeerReorderSetup);
    Tlv(out + 4, WcnWmiTagReorderQueueSetup, 36);
    Put32(out + 8, vdev);
    memcpy(out + 12, mac, 6);
    Put32(out + 20, tid);
    Put32(out + 24, (uint32_t)(paddr & 0xFFFFFFFFu));
    Put32(out + 28, (uint32_t)(paddr >> 32));
    Put32(out + 32, tid);                             /* queue_no */
    Put32(out + 36, ba_valid);
    Put32(out + 40, ba_size);
    return WcnReorderSetupBodyBytes;
}

/* qwz_hal_reo_qdesc_size (qwz.c:22729-22748). */
uint32_t WcnM5a2QdescSize(uint32_t ba, unsigned tid)
{
    unsigned ext;
    if (ba <= 1) ext = tid != WcnReoNonQosTid ? 1 : 0;
    else if (ba <= 105) ext = 1;
    else if (ba <= 210) ext = 2;
    else ext = 3;
    return WcnReoQueueBytes + ext * WcnReoQueueExtBytes;
}

/* qwz_peer_rx_tid_setup sizes QoS tids for DP_BA_WIN_SZ_MAX and the non-QoS tid for ba_win_sz (23149-23152). */
uint32_t WcnM5a2QdescOffset(unsigned tid)
{
    return (uint32_t)(tid < WcnReoNonQosTid ? tid : WcnReoNonQosTid) * WcnReoQosBytes;
}

unsigned WcnM5a2TidToAc(unsigned tid)
{
    if (tid == 0 || tid == 3) return 0;   /* EDCA_AC_BE */
    if (tid == 1 || tid == 2) return 1;   /* EDCA_AC_BK */
    if (tid == 4 || tid == 5) return 2;   /* EDCA_AC_VI */
    return 3;                             /* EDCA_AC_VO */
}

static uint32_t DescHeader(unsigned buffer_type, uint32_t magic)
{
    return (uint32_t)ReoOwned | (uint32_t)buffer_type << 4 | magic << 8;
}

/* qwz_hal_reo_qdesc_setup (qwz.c:22761-22836), PN type HAL_PN_TYPE_NONE. */
void WcnM5a2QdescSetup(uint8_t *out, unsigned tid, uint32_t ba, uint32_t start_seq)
{
    static const uint32_t magic[3] = { ReoMagic1, ReoMagic2, ReoMagic3 };
    uint32_t info0, info1 = 0;
    if (!out) return;
    memset(out, 0, WcnReoQueueBytes);
    Put32(out, DescHeader(ReoQueueDesc, ReoMagic0));
    Put32(out + 4, tid & 0xFFFFu);                    /* rx_queue_num */
    info0 = REO_INFO0_VLD | 1u << REO_INFO0_ASSOC_LNK_SHIFT | WcnM5a2TidToAc(tid) << REO_INFO0_AC_SHIFT;
    if (ba < 1) ba = 1;
    if (ba == 1 && tid != WcnReoNonQosTid) ++ba;
    if (ba == 1) info0 |= REO_INFO0_RETRY;
    info0 |= ((ba - 1) << REO_INFO0_BA_SHIFT) & REO_INFO0_BA_MASK;
    info0 |= REO_INFO0_IGNORE_AMPDU;
    if (start_seq <= 0xFFF) info1 = (start_seq << REO_INFO1_SSN_SHIFT) & REO_INFO1_SSN_MASK;
    Put32(out + 8, info0);
    Put32(out + 12, info1);
    if (tid == WcnReoNonQosTid) return;
    for (unsigned i = 0; i < 3; ++i) {
        uint8_t *ext = out + WcnReoQueueBytes + i * WcnReoQueueExtBytes;
        memset(ext, 0, WcnReoQueueExtBytes);
        Put32(ext, DescHeader(ReoQueueExtDesc, magic[i]));
    }
}

static const char *const StepNames[3] = {
    "WMI PEER_CREATE", "WMI PEER_SET_PARAM DEFAULT_ROUTING", "WMI PEER_REORDER_QUEUE_SETUP"
};

const char *WcnM5a2StepName(unsigned index)
{
    return index < 2 ? StepNames[index] : StepNames[2];
}

size_t WcnM5a2StepBody(unsigned index, const uint8_t bssid[6], uint32_t qdesc_dma, uint8_t *out, size_t capacity)
{
    unsigned tid;
    if (index == 0) return WcnM5a2PeerCreateBody(0, bssid, out, capacity);
    if (index == 1)
        return WcnM5a2PeerSetParamBody(0, bssid, WcnPeerSetDefaultRouting, WcnM5a2DefaultRouting, out, capacity);
    if (index >= WcnM5a2Steps || !qdesc_dma) return 0;
    tid = index - 2;
    return WcnM5a2ReorderSetupBody(0, bssid, tid, (uint64_t)qdesc_dma + WcnM5a2QdescOffset(tid), 1, 1,
                                   out, capacity);
}

/* qwz_dp_htt_htc_t2h_msg_handler PEER_MAP / PEER_MAP2 (qwz.c:13169-13193), qwz_dp_get_mac_addr (13042). */
int WcnM5a2PeerMap(const uint8_t *body, size_t bytes, WcnPeerMap *m)
{
    uint32_t info, info1;
    if (!m) return 0;
    memset(m, 0, sizeof(*m));
    if (!body || bytes < 4) return 0;
    info = Get32(body);
    m->type = info & 0xFF;
    if (m->type != WcnHttT2hPeerMap && m->type != WcnHttT2hPeerMap2) return 0;
    if (bytes < (m->type == WcnHttT2hPeerMap2 ? 16u : 12u)) return -1;
    m->vdev_id = (info >> 8) & 0xFF;
    m->peer_id = info >> 16;
    memcpy(m->mac, body + 4, 4);
    info1 = Get32(body + 8);
    m->mac[4] = (uint8_t)info1;
    m->mac[5] = (uint8_t)(info1 >> 8);
    if (m->type == WcnHttT2hPeerMap2) {
        m->hw_peer_id = info1 >> 16;
        m->ast_hash = Get32(body + 12) & 0xFFFF;
    }
    return 1;
}
