# Сверка раскладки qwz/ath12k, набор m5c1 (0.7.0.38)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `BUFFER_ADDR_INFO1_ADDR` | 0xFF | 0xFF |  |
| `BUFFER_ADDR_INFO1_RET_BUF_MGR` | 0xF00 | 0xF00 |  |
| `BUFFER_ADDR_INFO1_SW_COOKIE` | 0xFFFFF000 | 0xFFFFF000 |  |
| `DP_RX_BUFFER_SIZE` | 0x800 | 0x800 |  |
| `DP_RX_DECAP_TYPE_ETHERNET2_DIX` | 0x2 | 0x2 |  |
| `DP_RX_DECAP_TYPE_NATIVE_WIFI` | 0x1 | 0x1 |  |
| `DP_RX_DECAP_TYPE_RAW` | 0x0 | 0x0 |  |
| `HAL_REO_DEST_RING_BUFFER_TYPE_MSDU` | 0x0 | 0x0 |  |
| `HAL_REO_DEST_RING_INFO0_BUFFER_TYPE` | 0x1 | 0x1 |  |
| `HAL_REO_DEST_RING_INFO0_ERROR_CODE` | 0xF8 | 0xF8 |  |
| `HAL_REO_DEST_RING_INFO0_PUSH_REASON` | 0x6 | 0x6 |  |
| `HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED` | 0x0 | 0x0 |  |
| `HAL_REO_DEST_RING_PUSH_REASON_ROUTING_INSTRUCTION` | 0x1 | 0x1 |  |
| `HAL_RX_BUF_RBM_SW1_BM` | 0x6 | 0x6 |  |
| `HAL_SRNG_RING_ID_REO2SW0` | 0x0 | 0x0 |  |
| `HAL_SRNG_RING_ID_REO2SW1` | 0x1 | 0x1 |  |
| `HAL_SRNG_RING_ID_REO2SW4` | 0x4 | 0x4 |  |
| `HAL_SRNG_RING_ID_WBM2SW3_RELEASE` | 0x83 | 0x83 |  |
| `offsetof ath12k_buffer_addr.info0` | 0 | 0 |  |
| `offsetof ath12k_buffer_addr.info1` | 4 | 4 |  |
| `offsetof hal_reo_dest_ring.buf_addr_info` | 0 | 0 |  |
| `offsetof hal_reo_dest_ring.buf_va_hi` | 24 | 24 |  |
| `offsetof hal_reo_dest_ring.buf_va_lo` | 20 | 20 |  |
| `offsetof hal_reo_dest_ring.info0` | 28 | 28 |  |
| `offsetof hal_reo_dest_ring.rx_mpdu_info` | 8 | 8 |  |
| `offsetof hal_reo_dest_ring.rx_msdu_info` | 16 | 16 |  |
| `offsetof hal_rx_desc_wcn7850.mpdu_start` | 152 | 152 |  |
| `offsetof hal_rx_desc_wcn7850.mpdu_start_tag` | 144 | 144 |  |
| `offsetof hal_rx_desc_wcn7850.msdu_end` | 8 | 8 |  |
| `offsetof hal_rx_desc_wcn7850.msdu_end_tag` | 0 | 0 |  |
| `offsetof hal_rx_desc_wcn7850.msdu_payload` | 400 | 400 |  |
| `offsetof hal_rx_desc_wcn7850.pkt_hdr_tlv` | 272 | 272 |  |
| `offsetof hal_rx_desc_wcn7850.rx_padding0` | 136 | 136 |  |
| `offsetof rx_mpdu_desc.info0` | 0 | 0 |  |
| `offsetof rx_mpdu_desc.meta_data` | 4 | — | нет с одной стороны |
| `offsetof rx_mpdu_desc.peer_meta_data` | — | 4 | нет с одной стороны |
| `offsetof rx_mpdu_start_qcn9274.addr1` | 60 | 60 |  |
| `offsetof rx_mpdu_start_qcn9274.addr2` | 66 | 66 |  |
| `offsetof rx_mpdu_start_qcn9274.addr3` | 72 | 72 |  |
| `offsetof rx_mpdu_start_qcn9274.frame_ctrl` | 56 | 56 |  |
| `offsetof rx_mpdu_start_qcn9274.info2` | 28 | 28 |  |
| `offsetof rx_mpdu_start_qcn9274.info4` | 44 | 44 |  |
| `offsetof rx_mpdu_start_qcn9274.sw_peer_id` | 42 | 42 |  |
| `offsetof rx_msdu_desc.info0` | 0 | 0 |  |
| `offsetof rx_msdu_end_qcn9274.info10` | 72 | 72 |  |
| `offsetof rx_msdu_end_qcn9274.info11` | 76 | 76 |  |
| `offsetof rx_msdu_end_qcn9274.info13` | 120 | 120 |  |
| `offsetof rx_msdu_end_qcn9274.info14` | 124 | 124 |  |
| `offsetof rx_msdu_end_qcn9274.info5` | 42 | 42 |  |
| `offsetof rx_msdu_end_qcn9274.phy_meta_data` | 100 | 100 |  |
| `offsetof rx_pkt_hdr_tlv.phy_ppdu_id` | 8 | 8 |  |
| `offsetof rx_pkt_hdr_tlv.rx_pkt_hdr` | 16 | 16 |  |
| `offsetof rx_pkt_hdr_tlv.tag` | 0 | 0 |  |
| `offsetof wmi_peer_set_param_cmd.param_id` | 16 | 16 |  |
| `offsetof wmi_peer_set_param_cmd.param_value` | 20 | 20 |  |
| `offsetof wmi_peer_set_param_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_peer_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_set_param_cmd.vdev_id` | 4 | 4 |  |
| `RX_BE_PADDING0_BYTES` | 0x8 | 0x8 |  |
| `RX_MPDU_DESC_META_DATA_PEER_ID` | 0xFFFF | — | нет с одной стороны |
| `RX_MPDU_START_INFO2_TID` | 0x78000 | 0x78000 |  |
| `RX_MPDU_START_INFO4_MPDU_FCTRL_VALID` | 0x1 | 0x1 |  |
| `RX_MPDU_START_INFO4_MPDU_SEQ_NUM` | 0xFFF00000 | 0xFFF00000 |  |
| `RX_MSDU_DESC_INFO0_FIRST_MSDU_IN_MPDU` | 0x1 | 0x1 |  |
| `RX_MSDU_DESC_INFO0_LAST_MSDU_IN_MPDU` | 0x2 | 0x2 |  |
| `RX_MSDU_DESC_INFO0_MSDU_CONTINUATION` | 0x4 | 0x4 |  |
| `RX_MSDU_END_INFO10_MSDU_LENGTH` | 0x3FFF | 0x3FFF |  |
| `RX_MSDU_END_INFO11_DECAP_FORMAT` | 0x300 | 0x300 |  |
| `RX_MSDU_END_INFO13_A_MSDU_ERROR` | 0x1000 | 0x1000 |  |
| `RX_MSDU_END_INFO13_DECRYPT_ERR` | 0x20000000 | 0x20000000 |  |
| `RX_MSDU_END_INFO13_FCS_ERR` | 0x80000000 | 0x80000000 |  |
| `RX_MSDU_END_INFO13_MPDU_LEN_ERR` | 0x8000000 | 0x8000000 |  |
| `RX_MSDU_END_INFO13_MSDU_LEN_ERR` | 0x20000 | 0x20000 |  |
| `RX_MSDU_END_INFO13_OVERFLOW_ERR` | 0x10000 | 0x10000 |  |
| `RX_MSDU_END_INFO13_TKIP_MIC_ERR` | 0x10000000 | 0x10000000 |  |
| `RX_MSDU_END_INFO14_MSDU_DONE` | 0x80000000 | 0x80000000 |  |
| `RX_MSDU_END_INFO5_FIRST_MSDU` | 0x1000 | 0x1000 |  |
| `RX_MSDU_END_INFO5_L3_HDR_PADDING` | 0xC00 | 0xC00 |  |
| `RX_MSDU_END_INFO5_LAST_MSDU` | 0x2000 | 0x2000 |  |
| `sizeof ath12k_buffer_addr` | 8 | 8 |  |
| `sizeof hal_reo_dest_ring` | 32 | 32 |  |
| `sizeof hal_rx_desc_wcn7850` | 400 | 400 |  |
| `sizeof rx_mpdu_desc` | 8 | 8 |  |
| `sizeof rx_mpdu_start_qcn9274` | 120 | 120 |  |
| `sizeof rx_msdu_desc` | 4 | 4 |  |
| `sizeof rx_msdu_end_qcn9274` | 128 | 128 |  |
| `sizeof rx_pkt_hdr_tlv` | 128 | 128 |  |
| `sizeof wmi_peer_set_param_cmd` | 24 | 24 |  |
| `WMI_PEER_AUTHORIZE` | 0x3 | 0x3 |  |
| `WMI_PEER_SET_PARAM_CMDID` | 0x6004 | 0x6004 |  |
| `WMI_TAG_PEER_SET_PARAM_CMD` | 0x64 | 0x64 |  |

Не найдено в ath12k: `RX_MPDU_DESC_META_DATA_PEER_ID`

Расхождений по значениям: 0.
