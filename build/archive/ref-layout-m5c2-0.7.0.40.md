# Сверка раскладки qwz/ath12k, набор m5c2 (0.7.0.40)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `DP_TX_DESC_ID_MAC_ID` | 0x3 | 0x3 |  |
| `DP_TX_DESC_ID_MSDU_ID` | 0x7FFFC | 0x7FFFC |  |
| `DP_TX_DESC_ID_POOL_ID` | 0x180000 | 0x180000 |  |
| `HAL_RX_BUF_RBM_SW0_BM` | 0x5 | 0x5 |  |
| `HAL_SEQ_WCSS_UMAC_TCL_REG` | 0xA44000 | 0xA44000 |  |
| `HAL_SRNG_RING_ID_SW2TCL1` | 0x18 | 0x18 |  |
| `HAL_SRNG_RING_ID_WBM2SW0_RELEASE` | 0x80 | 0x80 |  |
| `HAL_TCL_DATA_CMD_INFO0_BANK_ID` | 0xFC | 0xFC |  |
| `HAL_TCL_DATA_CMD_INFO0_DESC_TYPE` | 0x2 | 0x2 |  |
| `HAL_TCL_DATA_CMD_INFO1_CMD_NUM` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HAL_TCL_DATA_CMD_INFO2_DATA_LEN` | 0xFFFF | 0xFFFF |  |
| `HAL_TCL_DATA_CMD_INFO2_PKT_OFFSET` | 0xFF800000 | 0xFF800000 |  |
| `HAL_TCL_DATA_CMD_INFO2_TO_FW` | 0x200000 | 0x200000 |  |
| `HAL_TCL_DATA_CMD_INFO3_PMAC_ID` | 0x600 | 0x600 |  |
| `HAL_TCL_DATA_CMD_INFO3_TID` | 0xF0 | 0xF0 |  |
| `HAL_TCL_DATA_CMD_INFO3_TID_OVERWRITE` | 0x1 | 0x1 |  |
| `HAL_TCL_DATA_CMD_INFO3_VDEV_ID` | 0xFF000000 | 0xFF000000 |  |
| `HAL_TCL_DATA_CMD_INFO4_CACHE_SET_NUM` | 0xF00000 | 0xF00000 |  |
| `HAL_TCL_DATA_CMD_INFO4_SEARCH_INDEX` | 0xFFFFF | 0xFFFFF |  |
| `HAL_TCL_DESC_TYPE_BUFFER` | 0x0 | 0x0 |  |
| `HAL_TCL_ENCAP_TYPE_NATIVE_WIFI` | 0x1 | 0x1 |  |
| `HAL_TCL_SW_CONFIG_BANK_ADDR` | 0xA4408C | 0xA4408C |  |
| `HAL_TCL1_RING_HP` | 0x2000 | 0x2000 |  |
| `HAL_TX_ADDRX_EN` | 0x1 | 0x1 |  |
| `HAL_TX_ADDRY_EN` | 0x2 | 0x2 |  |
| `HAL_TX_BANK_CONFIG_ADDRX_EN` | 0x400 | — | нет с одной стороны |
| `HAL_TX_BANK_CONFIG_ADDRY_EN` | 0x800 | — | нет с одной стороны |
| `HAL_TX_BANK_CONFIG_ENCAP_TYPE` | 0x6 | — | нет с одной стороны |
| `HAL_TX_BANK_CONFIG_ENCRYPT_TYPE` | 0x78 | — | нет с одной стороны |
| `HAL_TX_BANK_CONFIG_EPD` | 0x1 | — | нет с одной стороны |
| `HAL_TX_BANK_CONFIG_INDEX_LOOKUP_EN` | 0x200 | — | нет с одной стороны |
| `HAL_TX_BANK_CONFIG_VDEV_ID_CHECK_EN` | 0x4000 | — | нет с одной стороны |
| `HAL_WBM_REL_HTT_TX_COMP_STATUS_OK` | 0x0 | 0x0 |  |
| `HAL_WBM_REL_SRC_MODULE_FW` | 0x3 | 0x3 |  |
| `HAL_WBM_REL_SRC_MODULE_TQM` | 0x0 | 0x0 |  |
| `HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE` | 0x7 | 0x7 |  |
| `HAL_WBM_RELEASE_INFO0_TQM_RELEASE_REASON` | 0x1E000 | — | нет с одной стороны |
| `HAL_WBM_RELEASE_INFO1_TRANSMIT_COUNT` | 0x7F000000 | — | нет с одной стороны |
| `HAL_WBM_RELEASE_INFO2_ACK_FRAME_RSSI` | 0xFF | — | нет с одной стороны |
| `HAL_WBM_RELEASE_TX_INFO0_TQM_RELEASE_REASON` | — | 0x7E000 | нет с одной стороны |
| `HAL_WBM_TQM_REL_REASON_FRAME_ACKED` | 0x0 | 0x0 |  |
| `HTT_TCL_META_DATA_PDEV_ID` | 0xC00 | 0x1800 | **≠** |
| `HTT_TCL_META_DATA_TYPE` | 0x1 | 0x3 | **≠** |
| `HTT_TCL_META_DATA_VALID_HTT` | 0x2 | 0x4 | **≠** |
| `HTT_TCL_META_DATA_VDEV_ID` | 0x3FC | 0x7F8 | **≠** |
| `HTT_TX_WBM_COMP_INFO0_STATUS` | 0x1E000 | 0x1E000 |  |
| `offsetof ath12k_buffer_addr.info0` | 0 | 0 |  |
| `offsetof ath12k_buffer_addr.info1` | 4 | 4 |  |
| `offsetof hal_tcl_data_cmd.buf_addr_info` | 0 | 0 |  |
| `offsetof hal_tcl_data_cmd.info0` | 8 | 8 |  |
| `offsetof hal_tcl_data_cmd.info1` | 12 | 12 |  |
| `offsetof hal_tcl_data_cmd.info2` | 16 | 16 |  |
| `offsetof hal_tcl_data_cmd.info3` | 20 | 20 |  |
| `offsetof hal_tcl_data_cmd.info4` | 24 | 24 |  |
| `offsetof hal_tcl_data_cmd.info5` | 28 | 28 |  |
| `offsetof hal_wbm_release_ring.buf_addr_info` | 0 | 0 |  |
| `offsetof hal_wbm_release_ring.info0` | 8 | 8 |  |
| `offsetof hal_wbm_release_ring.info1` | 12 | 12 |  |
| `offsetof hal_wbm_release_ring.info2` | 16 | 16 |  |
| `sizeof ath12k_buffer_addr` | 8 | 8 |  |
| `sizeof hal_tcl_data_cmd` | 32 | 32 |  |
| `sizeof hal_wbm_release_ring` | 32 | 32 |  |

Не найдено в qwz: `HAL_WBM_RELEASE_TX_INFO0_TQM_RELEASE_REASON`

Не найдено в ath12k: `HAL_TX_BANK_CONFIG_EPD`, `HAL_TX_BANK_CONFIG_ENCAP_TYPE`, `HAL_TX_BANK_CONFIG_ENCRYPT_TYPE`, `HAL_TX_BANK_CONFIG_INDEX_LOOKUP_EN`, `HAL_TX_BANK_CONFIG_ADDRX_EN`, `HAL_TX_BANK_CONFIG_ADDRY_EN`, `HAL_TX_BANK_CONFIG_VDEV_ID_CHECK_EN`, `HAL_WBM_RELEASE_INFO0_TQM_RELEASE_REASON`, `HAL_WBM_RELEASE_INFO1_TRANSMIT_COUNT`, `HAL_WBM_RELEASE_INFO2_ACK_FRAME_RSSI`

Расхождений по значениям: 4.
