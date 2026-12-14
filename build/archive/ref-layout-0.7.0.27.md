# Сверка раскладки HTT/RX для M4a (0.7.0.27)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `DP_RX_BUFFER_ALIGN_SIZE` | 0x80 | 0x80 |  |
| `DP_RX_BUFFER_SIZE` | 0x800 | 0x800 |  |
| `DP_RX_MAC_BUF_RING_SIZE` | — | 0x1000 | нет с одной стороны |
| `DP_RXDMA_BUF_RING_SIZE` | 0x1000 | — | нет с одной стороны |
| `DP_RXDMA_ERR_DST_RING_SIZE` | 0x400 | 0x400 |  |
| `DP_RXDMA_REFILL_RING_SIZE` | 0x800 | 0x800 |  |
| `HAL_ADDR_LSB_REG_MASK` | 0xFFFFFFFF | 0xFFFFFFFF |  |
| `HAL_ADDR_MSB_REG_SHIFT` | 0x20 | 0x20 |  |
| `HAL_RING_BASE_ALIGN` | 0x8 | 0x8 |  |
| `HAL_RX_BE_PKT_HDR_TLV_LEN` | 0x70 | 0x70 |  |
| `HAL_RXDMA_RING_MAX_SIZE_BE` | 0xFFFFF | 0xFFFFF |  |
| `HAL_SRNG_NUM_PMAC_RINGS` | 0x15 | 0x18 | **≠** |
| `HAL_SRNG_RING_ID_DMAC_CMN_ID_START` | 0xA0 | 0xA0 |  |
| `HAL_SRNG_RING_ID_MAX` | 0xCC | 0xCF | **≠** |
| `HAL_SRNG_RING_ID_PMAC1_ID_START` | 0xB8 | 0xB8 |  |
| `HAL_SRNG_RING_ID_WMAC1_RXDMA2SW0` | 0xB9 | 0xBA | **≠** |
| `HAL_SRNG_RINGS_PER_PMAC` | 0x7 | 0x8 | **≠** |
| `HAL_SRNG_SW2RXDMA_BUF0` | 0xA0 | 0xA0 |  |
| `HAL_SRNG_SW2RXDMA_BUF1` | 0xA1 | 0xA1 |  |
| `HTT_H2T_MSG_TYPE_RX_RING_SELECTION_CFG` | 0xC | 0xC |  |
| `HTT_H2T_MSG_TYPE_SRING_SETUP` | 0xB | 0xB |  |
| `HTT_H2T_MSG_TYPE_VERSION_REQ` | 0x0 | 0x0 |  |
| `HTT_HOST1_TO_FW_RXBUF_RING` | 0x5 | 0x5 |  |
| `HTT_HW_TO_SW_RING` | 0x0 | 0x0 |  |
| `HTT_RX_FILTER_TLV_FLAGS_MPDU_START` | 0x1 | 0x1 |  |
| `HTT_RX_FILTER_TLV_FLAGS_MSDU_END` | 0x8 | 0x8 |  |
| `HTT_RX_FILTER_TLV_FLAGS_RX_PACKET` | 0x4 | 0x4 |  |
| `HTT_RX_FP_CTRL_PKT_FILTER_TLV_FLAGS2_BAR` | 0x1000000 | 0x1000000 |  |
| `HTT_RX_FP_DATA_PKT_FILTER_TLV_FLASG3_MCAST` | 0x40000 | 0x40000 |  |
| `HTT_RX_FP_DATA_PKT_FILTER_TLV_FLASG3_NULL_DATA` | 0x1000000 | 0x1000000 |  |
| `HTT_RX_FP_DATA_PKT_FILTER_TLV_FLASG3_UCAST` | 0x200000 | 0x200000 |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO0_MSG_TYPE` | 0xFF | 0xFF |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO0_OFFSET_VALID` | 0x4000000 | 0x4000000 |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO0_PDEV_ID` | 0xFF00 | 0xFF00 |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO0_PS` | 0x2000000 | 0x2000000 |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO0_RING_ID` | 0xFF0000 | 0xFF0000 |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO0_SS` | 0x1000000 | 0x1000000 |  |
| `HTT_RX_RING_SELECTION_CFG_CMD_INFO1_BUF_SIZE` | 0xFFFF | 0xFFFF |  |
| `HTT_RX_RING_SELECTION_CFG_RX_ATTENTION_OFFSET` | 0xFFFF | 0xFFFF |  |
| `HTT_RX_RING_SELECTION_CFG_RX_HEADER_OFFSET` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_RX_RING_SELECTION_CFG_RX_MPDU_END_OFFSET` | 0xFFFF | 0xFFFF |  |
| `HTT_RX_RING_SELECTION_CFG_RX_MPDU_START_OFFSET` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_RX_RING_SELECTION_CFG_RX_MSDU_END_OFFSET` | 0xFFFF | 0xFFFF |  |
| `HTT_RX_RING_SELECTION_CFG_RX_MSDU_START_OFFSET` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_RX_RING_SELECTION_CFG_RX_PACKET_OFFSET` | 0xFFFF | 0xFFFF |  |
| `HTT_RXDMA_HOST_BUF_RING` | 0x0 | 0x0 |  |
| `HTT_RXDMA_NON_MONITOR_DEST_RING` | 0x7 | 0x7 |  |
| `HTT_SRNG_SETUP_CMD_INFO0_MSG_TYPE` | 0xFF | 0xFF |  |
| `HTT_SRNG_SETUP_CMD_INFO0_PDEV_ID` | 0xFF00 | 0xFF00 |  |
| `HTT_SRNG_SETUP_CMD_INFO0_RING_ID` | 0xFF0000 | 0xFF0000 |  |
| `HTT_SRNG_SETUP_CMD_INFO0_RING_TYPE` | 0xFF000000 | 0xFF000000 |  |
| `HTT_SRNG_SETUP_CMD_INFO1_RING_ENTRY_SIZE` | 0xFF0000 | 0xFF0000 |  |
| `HTT_SRNG_SETUP_CMD_INFO1_RING_FLAGS_HOST_FW_SWAP` | 0x10000000 | 0x10000000 |  |
| `HTT_SRNG_SETUP_CMD_INFO1_RING_FLAGS_MSI_SWAP` | 0x8000000 | 0x8000000 |  |
| `HTT_SRNG_SETUP_CMD_INFO1_RING_FLAGS_TLV_SWAP` | 0x20000000 | 0x20000000 |  |
| `HTT_SRNG_SETUP_CMD_INFO1_RING_LOOP_CNT_DIS` | 0x2000000 | 0x2000000 |  |
| `HTT_SRNG_SETUP_CMD_INFO1_RING_SIZE` | 0xFFFF | 0xFFFF |  |
| `HTT_SRNG_SETUP_CMD_INFO2_INTR_LOW_THRESH` | 0xFFFF | 0xFFFF |  |
| `HTT_SRNG_SETUP_CMD_INFO2_PRE_FETCH_TIMER_CFG` | 0x10000 | 0x70000 | **≠** |
| `HTT_SRNG_SETUP_CMD_INFO2_RESPONSE_REQUIRED` | 0x80000 | 0x80000 |  |
| `HTT_SRNG_SETUP_CMD_INTR_INFO_BATCH_COUNTER_THRESH` | 0x7FFF | 0x7FFF |  |
| `HTT_SRNG_SETUP_CMD_INTR_INFO_INTR_TIMER_THRESH` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_SRNG_SETUP_CMD_INTR_INFO_SW_INTR_MODE` | 0x8000 | 0x8000 |  |
| `HTT_SW_TO_HW_RING` | 0x1 | 0x1 |  |
| `HTT_SW_TO_SW_RING` | 0x2 | 0x2 |  |
| `HTT_T2H_MSG_TYPE_VERSION_CONF` | 0x0 | 0x0 |  |
| `offsetof hal_rx_desc_wcn7850.mpdu_start` | 152 | 152 |  |
| `offsetof hal_rx_desc_wcn7850.mpdu_start_tag` | 144 | 144 |  |
| `offsetof hal_rx_desc_wcn7850.msdu_end` | 8 | 8 |  |
| `offsetof hal_rx_desc_wcn7850.msdu_end_tag` | 0 | 0 |  |
| `offsetof hal_rx_desc_wcn7850.msdu_payload` | 400 | 400 |  |
| `offsetof hal_rx_desc_wcn7850.pkt_hdr_tlv` | 272 | 272 |  |
| `offsetof hal_rx_desc_wcn7850.rx_padding0` | 136 | 136 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.info0` | 0 | 0 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.info1` | 4 | 4 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.pkt_type_en_flags0` | 8 | 8 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.pkt_type_en_flags1` | 12 | 12 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.pkt_type_en_flags2` | 16 | 16 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.pkt_type_en_flags3` | 20 | 20 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.rx_attn_offset` | 40 | 40 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.rx_filter_tlv` | 24 | 24 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.rx_mpdu_offset` | 32 | 32 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.rx_msdu_offset` | 36 | 36 |  |
| `offsetof htt_rx_ring_selection_cfg_cmd.rx_packet_offset` | 28 | 28 |  |
| `offsetof htt_srng_setup_cmd.info0` | 0 | 0 |  |
| `offsetof htt_srng_setup_cmd.info1` | 12 | 12 |  |
| `offsetof htt_srng_setup_cmd.info2` | 48 | 48 |  |
| `offsetof htt_srng_setup_cmd.intr_info` | 44 | 44 |  |
| `offsetof htt_srng_setup_cmd.msi_data` | 40 | 40 |  |
| `offsetof htt_srng_setup_cmd.ring_base_addr_hi` | 8 | 8 |  |
| `offsetof htt_srng_setup_cmd.ring_base_addr_lo` | 4 | 4 |  |
| `offsetof htt_srng_setup_cmd.ring_head_off32_remote_addr_hi` | 20 | 20 |  |
| `offsetof htt_srng_setup_cmd.ring_head_off32_remote_addr_lo` | 16 | 16 |  |
| `offsetof htt_srng_setup_cmd.ring_msi_addr_hi` | 36 | 36 |  |
| `offsetof htt_srng_setup_cmd.ring_msi_addr_lo` | 32 | 32 |  |
| `offsetof htt_srng_setup_cmd.ring_tail_off32_remote_addr_hi` | 28 | 28 |  |
| `offsetof htt_srng_setup_cmd.ring_tail_off32_remote_addr_lo` | 24 | 24 |  |
| `RX_BE_PADDING0_BYTES` | 0x8 | 0x8 |  |
| `sizeof hal_reo_entrance_ring` | 32 | 32 |  |
| `sizeof hal_rx_desc_wcn7850` | 400 | 400 |  |
| `sizeof hal_wbm_buffer_ring` | 8 | 8 |  |
| `sizeof htt_rx_ring_selection_cfg_cmd` | 68 | 68 |  |
| `sizeof htt_srng_setup_cmd` | 52 | 52 |  |
| `sizeof rx_mpdu_start_qcn9274` | 120 | 120 |  |
| `sizeof rx_msdu_end_qcn9274` | 128 | 128 |  |
| `sizeof rx_pkt_hdr_tlv` | 128 | 128 |  |

Не найдено в qwz: `HAL_SRNG_RING_ID_WMAC1_SW2RXDMA0_BUF`, `HAL_SRNG_RING_ID_WMAC1_SW2RXDMA1_BUF`, `DP_RX_MAC_BUF_RING_SIZE`

Не найдено в ath12k: `HAL_SRNG_RING_ID_WMAC1_SW2RXDMA0_BUF`, `HAL_SRNG_RING_ID_WMAC1_SW2RXDMA1_BUF`, `DP_RXDMA_BUF_RING_SIZE`

Расхождений по значениям: 5.
