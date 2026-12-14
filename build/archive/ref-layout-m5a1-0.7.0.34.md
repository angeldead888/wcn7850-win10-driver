# Сверка раскладки qwz/ath12k, набор m5a1 (0.7.0.34)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `ATH12K_HW_RATE_CCK_LP_11M` | 0x0 | — | нет с одной стороны |
| `ATH12K_HW_RATE_CCK_LP_1M` | 0x3 | — | нет с одной стороны |
| `ATH12K_HW_RATE_CCK_LP_2M` | 0x2 | — | нет с одной стороны |
| `ATH12K_HW_RATE_CCK_LP_5_5M` | 0x1 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_12M` | 0x2 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_18M` | 0x6 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_24M` | 0x1 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_36M` | 0x5 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_48M` | 0x0 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_54M` | 0x4 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_6M` | 0x3 | — | нет с одной стороны |
| `ATH12K_HW_RATE_OFDM_9M` | 0x7 | — | нет с одной стороны |
| `ATH12K_RC_NSS_OFFSET` | 0x5 | 0x5 |  |
| `ATH12K_RC_PREAMBLE_OFFSET` | 0x8 | 0x8 |  |
| `ATH12K_RC_VERSION_OFFSET` | 0x1C | 0x1C |  |
| `MODE_11A` | 0x0 | 0x0 |  |
| `MODE_11B` | 0x2 | 0x2 |  |
| `MODE_11G` | 0x1 | 0x1 |  |
| `MODE_11NA_HT20` | 0x4 | 0x4 |  |
| `MODE_11NA_HT40` | 0x6 | 0x6 |  |
| `MODE_11NG_HT20` | 0x5 | 0x5 |  |
| `MODE_11NG_HT40` | 0x7 | 0x7 |  |
| `offsetof wmi_channel.band_center_freq1` | 8 | 8 |  |
| `offsetof wmi_channel.band_center_freq2` | 12 | 12 |  |
| `offsetof wmi_channel.info` | 16 | 16 |  |
| `offsetof wmi_channel.mhz` | 4 | 4 |  |
| `offsetof wmi_channel.reg_info_1` | 20 | 20 |  |
| `offsetof wmi_channel.reg_info_2` | 24 | 24 |  |
| `offsetof wmi_channel.tlv_header` | 0 | 0 |  |
| `offsetof wmi_ssid.ssid` | 4 | 4 |  |
| `offsetof wmi_ssid.ssid_len` | 0 | 0 |  |
| `offsetof wmi_vdev_set_param_cmd.param_id` | 8 | 8 |  |
| `offsetof wmi_vdev_set_param_cmd.param_value` | 12 | 12 |  |
| `offsetof wmi_vdev_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_set_param_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_start_request_cmd.bcn_tx_rate` | 60 | 60 |  |
| `offsetof wmi_vdev_start_request_cmd.bcn_txpower` | 64 | 64 |  |
| `offsetof wmi_vdev_start_request_cmd.beacon_interval` | 12 | 12 |  |
| `offsetof wmi_vdev_start_request_cmd.cac_duration_ms` | 88 | 88 |  |
| `offsetof wmi_vdev_start_request_cmd.disable_hw_ack` | 72 | 72 |  |
| `offsetof wmi_vdev_start_request_cmd.dtim_period` | 16 | 16 |  |
| `offsetof wmi_vdev_start_request_cmd.eht_ops` | 108 | 108 |  |
| `offsetof wmi_vdev_start_request_cmd.flags` | 20 | 20 |  |
| `offsetof wmi_vdev_start_request_cmd.he_ops` | 84 | 84 |  |
| `offsetof wmi_vdev_start_request_cmd.mbssid_flags` | 100 | 100 |  |
| `offsetof wmi_vdev_start_request_cmd.mbssid_tx_vdev_id` | 104 | 104 |  |
| `offsetof wmi_vdev_start_request_cmd.min_data_rate` | 96 | 96 |  |
| `offsetof wmi_vdev_start_request_cmd.num_noa_descriptors` | 68 | 68 |  |
| `offsetof wmi_vdev_start_request_cmd.preferred_rx_streams` | 80 | 80 |  |
| `offsetof wmi_vdev_start_request_cmd.preferred_tx_streams` | 76 | 76 |  |
| `offsetof wmi_vdev_start_request_cmd.punct_bitmap` | 112 | 112 |  |
| `offsetof wmi_vdev_start_request_cmd.regdomain` | 92 | 92 |  |
| `offsetof wmi_vdev_start_request_cmd.requestor_id` | 8 | 8 |  |
| `offsetof wmi_vdev_start_request_cmd.ssid` | 24 | 24 |  |
| `offsetof wmi_vdev_start_request_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_start_request_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_start_resp_event.cfgd_rx_streams` | 32 | 32 |  |
| `offsetof wmi_vdev_start_resp_event.cfgd_tx_streams` | 28 | 28 |  |
| `offsetof wmi_vdev_start_resp_event.chain_mask` | 16 | 16 |  |
| `offsetof wmi_vdev_start_resp_event.max_allowed_tx_power` | — | 36 | нет с одной стороны |
| `offsetof wmi_vdev_start_resp_event.requestor_id` | 4 | 4 |  |
| `offsetof wmi_vdev_start_resp_event.resp_type` | 8 | 8 |  |
| `offsetof wmi_vdev_start_resp_event.smps_mode` | 20 | 20 |  |
| `offsetof wmi_vdev_start_resp_event.status` | 12 | 12 |  |
| `offsetof wmi_vdev_start_resp_event.vdev_id` | 0 | 0 |  |
| `sizeof wmi_channel` | 28 | 28 |  |
| `sizeof wmi_ssid` | 36 | 36 |  |
| `sizeof wmi_vdev_set_param_cmd` | 16 | 16 |  |
| `sizeof wmi_vdev_start_request_cmd` | 116 | 116 |  |
| `sizeof wmi_vdev_start_resp_event` | 36 | 40 | **≠** |
| `WMI_CHAN_INFO_ALLOW_HT` | 0x800 | 0x800 |  |
| `WMI_CHAN_INFO_MODE` | 0x3F | 0x3F |  |
| `WMI_CHAN_INFO_PASSIVE` | 0x80 | 0x80 |  |
| `WMI_CHAN_REG_INFO1_MAX_PWR` | 0xFF00 | 0xFF00 |  |
| `WMI_CHAN_REG_INFO1_MAX_REG_PWR` | 0xFF0000 | 0xFF0000 |  |
| `WMI_CHAN_REG_INFO2_ANT_MAX` | 0xFF | 0xFF |  |
| `WMI_CHAN_REG_INFO2_MAX_TX_PWR` | 0xFF00 | 0xFF00 |  |
| `WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP` | 0x1 | — | нет с одной стороны |
| `WMI_RATE_PREAMBLE_CCK` | 0x1 | 0x1 |  |
| `WMI_RATE_PREAMBLE_OFDM` | 0x0 | 0x0 |  |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 0x12 |  |
| `WMI_TAG_CHANNEL` | 0x50 | 0x50 |  |
| `WMI_TAG_VDEV_SET_PARAM_CMD` | 0x5F | 0x5F |  |
| `WMI_TAG_VDEV_START_REQUEST_CMD` | 0x58 | 0x58 |  |
| `WMI_TAG_VDEV_START_RESPONSE_EVENT` | 0x28 | 0x28 |  |
| `WMI_VDEV_PARAM_BEACON_INTERVAL` | 0x3 | 0x3 |  |
| `WMI_VDEV_PARAM_BEACON_RATE` | 0x5E | 0x5E |  |
| `WMI_VDEV_PARAM_MGMT_RATE` | 0x19 | 0x19 |  |
| `WMI_VDEV_SET_PARAM_CMDID` | 0x5008 | 0x5008 |  |
| `WMI_VDEV_START_LDPC_RX_ENABLED` | 0x8 | 0x8 |  |
| `WMI_VDEV_START_REQUEST_CMDID` | 0x5003 | 0x5003 |  |
| `WMI_VDEV_START_RESP_EVENT` | 0x0 | 0x0 |  |
| `WMI_VDEV_START_RESP_EVENTID` | 0x5001 | 0x5001 |  |
| `WMI_VDEV_START_RESPONSE_STATUS_SUCCESS` | 0x0 | 0x0 |  |

Не найдено в ath12k: `WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP`, `ATH12K_HW_RATE_CCK_LP_1M`, `ATH12K_HW_RATE_CCK_LP_2M`, `ATH12K_HW_RATE_CCK_LP_5_5M`, `ATH12K_HW_RATE_CCK_LP_11M`, `ATH12K_HW_RATE_OFDM_6M`, `ATH12K_HW_RATE_OFDM_9M`, `ATH12K_HW_RATE_OFDM_12M`, `ATH12K_HW_RATE_OFDM_18M`, `ATH12K_HW_RATE_OFDM_24M`, `ATH12K_HW_RATE_OFDM_36M`, `ATH12K_HW_RATE_OFDM_48M`, `ATH12K_HW_RATE_OFDM_54M`

Расхождений по значениям: 1.
