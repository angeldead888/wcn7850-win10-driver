# Сверка раскладки qwz/ath12k, набор m5c3 (0.7.0.41)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `ATH12K_HW_TXRX_NATIVE_WIFI` | 0x1 | — | нет с одной стороны |
| `DP_MAX_NWIFI_HDR_LEN` | — | 0x1E | нет с одной стороны |
| `DP_RX_DECAP_TYPE_NATIVE_WIFI` | 0x1 | 0x1 |  |
| `offsetof rx_mpdu_start_qcn9274.addr1` | 60 | 60 |  |
| `offsetof rx_mpdu_start_qcn9274.addr2` | 66 | 66 |  |
| `offsetof rx_mpdu_start_qcn9274.addr3` | 72 | 72 |  |
| `offsetof rx_mpdu_start_qcn9274.frame_ctrl` | 56 | 56 |  |
| `offsetof rx_mpdu_start_qcn9274.info2` | 28 | 28 |  |
| `offsetof rx_mpdu_start_qcn9274.info4` | 44 | 44 |  |
| `offsetof rx_mpdu_start_qcn9274.info6` | 52 | 52 |  |
| `offsetof rx_mpdu_start_qcn9274.qos_ctrl` | 86 | 86 |  |
| `RX_BE_PADDING0_BYTES` | 0x8 | 0x8 |  |
| `RX_MPDU_START_INFO2_TID` | 0x78000 | 0x78000 |  |
| `RX_MPDU_START_INFO6_NON_QOS` | 0x80000 | 0x80000 |  |
| `RX_MSDU_END_INFO10_MSDU_LENGTH` | 0x3FFF | 0x3FFF |  |
| `RX_MSDU_END_INFO11_DECAP_FORMAT` | 0x300 | 0x300 |  |
| `RX_MSDU_END_INFO5_L3_HDR_PADDING` | 0xC00 | 0xC00 |  |
| `sizeof rx_mpdu_start_qcn9274` | 120 | 120 |  |

Не найдено в qwz: `DP_MAX_NWIFI_HDR_LEN`

Не найдено в ath12k: `ATH12K_HW_TXRX_NATIVE_WIFI`

Расхождений по значениям: 0.
