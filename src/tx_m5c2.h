#ifndef WCN_TX_M5C2_H
#define WCN_TX_M5C2_H
#include <stddef.h>
#include <stdint.h>

/* M5c2: one DHCP DISCOVER through TCL data ring 0, completion from WBM2SW0 (qwz_dp_tx, qwz.c:23487-23716;
   qwz_hal_tx_cmd_desc_setup, 23451; TX bank, 14274-14358; qwz_dp_tx_status_parse, 14384).
   Native wifi encapsulation, open network. Layouts: build/ref-layout-m5c2-0.7.0.40.md. */
enum {
    WcnTclBankRegister = 0xa4408c,       /* HAL_TCL_SW_CONFIG_BANK_ADDR, bank 0 */
    /* qwz_dp_tx_get_vdev_bank_config for a STA vdev without peer_map_v2: ENCAP native wifi, INDEX_LOOKUP_EN,
       ADDRY_EN, VDEV_ID_CHECK_EN */
    WcnTclBankConfig = 1u << 1 | 1u << 9 | 1u << 11 | 1u << 14,
    WcnTclEntryBytes = 32,               /* struct hal_tcl_data_cmd */
    WcnTclRbm = 5,                       /* HAL_RX_BUF_RBM_SW0_BM -> WBM2SW0 */
    WcnTclMeta = 1,                      /* HTT_TCL_META_DATA_TYPE 1, vdev 0, pdev 0 */
    WcnTxFrameMax = 512,
    WcnDhcpBootpBytes = 300,
    WcnDhcpFrameBytes = 24 + 8 + 20 + 8 + WcnDhcpBootpBytes,
    WcnTxSourceTqm = 0, WcnTxSourceFw = 3, /* HAL_WBM_REL_SRC_MODULE_* */
    WcnDhcpOffer = 2
};

typedef struct {
    uint64_t paddr;                      /* 40 bits, of the buffer that is released */
    uint32_t info0, info1, info2, cookie;
    uint8_t source, reason, cc, tries, ok; /* reason: TQM release reason or HTT TX status, 0 = acked / OK */
    uint8_t ack_rssi;
    uint16_t peer_id;
} WcnTxStatus;

typedef struct {
    uint8_t type;                        /* DHCP message type, 0 = not our reply */
    uint8_t yiaddr[4], server[4];
} WcnDhcpReply;

/* DISCOVER as a native wifi data frame to the AP: broadcast flag 0, client MAC mac. Returns its length or 0. */
size_t WcnDhcpDiscover(const uint8_t bssid[6], const uint8_t mac[6], uint32_t xid, uint8_t *out, size_t capacity);
/* hal_tcl_data_cmd for a buffer; ast_index/ast_hash from PEER_MAP2. 0 on bad input. */
size_t WcnTclEntry(uint8_t out[WcnTclEntryBytes], uint64_t paddr, unsigned bytes, unsigned msdu_id,
                   unsigned ast_index, unsigned ast_hash);
void WcnTxComplete(const uint8_t entry[32], WcnTxStatus *st);
/* IPv4 packet -> BOOTREPLY for this xid and client MAC; returns the DHCP message type or 0. */
int WcnDhcpParse(const uint8_t *ip, size_t bytes, uint32_t xid, const uint8_t mac[6], WcnDhcpReply *r);
#endif
