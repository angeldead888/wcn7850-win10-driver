# Сверка раскладки qwz/ath12k, набор m5b (0.7.0.36)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `MODE_11A` | 0x0 | 0x0 |  |
| `MODE_11NA_HT40` | 0x6 | 0x6 |  |
| `offsetof wmi_mgmt_send_cmd.buf_len` | 28 | 28 |  |
| `offsetof wmi_mgmt_send_cmd.chanfreq` | 12 | 12 |  |
| `offsetof wmi_mgmt_send_cmd.desc_id` | 8 | 8 |  |
| `offsetof wmi_mgmt_send_cmd.frame_len` | 24 | 24 |  |
| `offsetof wmi_mgmt_send_cmd.paddr_hi` | 20 | 20 |  |
| `offsetof wmi_mgmt_send_cmd.paddr_lo` | 16 | 16 |  |
| `offsetof wmi_mgmt_send_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_mgmt_send_cmd.tx_params_valid` | 32 | 32 |  |
| `offsetof wmi_mgmt_send_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_mgmt_tx_compl_event.ack_rssi` | 16 | 16 |  |
| `offsetof wmi_mgmt_tx_compl_event.desc_id` | 0 | 0 |  |
| `offsetof wmi_mgmt_tx_compl_event.pdev_id` | 8 | 8 |  |
| `offsetof wmi_mgmt_tx_compl_event.ppdu_id` | 12 | 12 |  |
| `offsetof wmi_mgmt_tx_compl_event.status` | 4 | 4 |  |
| `offsetof wmi_peer_assoc_complete_cmd.auth_mode` | 172 | 172 |  |
| `offsetof wmi_peer_assoc_complete_cmd.bss_max_idle_option` | 168 | 168 |  |
| `offsetof wmi_peer_assoc_complete_cmd.min_data_rate` | 156 | 156 |  |
| `offsetof wmi_peer_assoc_complete_cmd.num_peer_ht_rates` | 76 | 76 |  |
| `offsetof wmi_peer_assoc_complete_cmd.num_peer_legacy_rates` | 72 | 72 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_associd` | 20 | 20 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_bw_rxnss_override` | 80 | 80 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_caps` | 28 | 28 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_eht_cap_mac` | 184 | 184 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_eht_cap_phy` | 192 | 192 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_eht_ops` | 204 | 204 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_eht_ppet` | 208 | 208 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_flags` | 24 | 24 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_flags_ext` | 176 | 176 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_cap_info` | 124 | 124 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_cap_info_ext` | 148 | 148 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_cap_info_internal` | 152 | 152 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_cap_phy` | 132 | 132 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_caps_6ghz` | 160 | 160 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_mcs` | 144 | 144 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_he_ops` | 128 | 128 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_ht_caps` | 36 | 36 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_ht_info` | 64 | 64 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_listen_intval` | 32 | 32 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_macaddr` | 4 | 4 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_max_mpdu` | 40 | 40 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_mpdu_density` | 44 | 44 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_new_assoc` | 16 | 16 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_nss` | 52 | 52 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_phymode` | 60 | 60 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_ppet` | 84 | 84 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_rate_caps` | 48 | 48 |  |
| `offsetof wmi_peer_assoc_complete_cmd.peer_vht_caps` | 56 | 56 |  |
| `offsetof wmi_peer_assoc_complete_cmd.punct_bitmap` | 180 | 180 |  |
| `offsetof wmi_peer_assoc_complete_cmd.sta_type` | 164 | 164 |  |
| `offsetof wmi_peer_assoc_complete_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_assoc_complete_cmd.vdev_id` | 12 | 12 |  |
| `offsetof wmi_peer_assoc_conf_event.peer_macaddr` | 4 | 4 |  |
| `offsetof wmi_peer_assoc_conf_event.vdev_id` | 0 | 0 |  |
| `offsetof wmi_peer_set_param_cmd.param_id` | 16 | 16 |  |
| `offsetof wmi_peer_set_param_cmd.param_value` | 20 | 20 |  |
| `offsetof wmi_peer_set_param_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_peer_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_set_param_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_ppe_threshold.numss_m1` | 0 | 0 |  |
| `offsetof wmi_ppe_threshold.ppet16_ppet8_ru3_ru0` | 8 | 8 |  |
| `offsetof wmi_vdev_up_cmd.nontx_profile_cnt` | 32 | 32 |  |
| `offsetof wmi_vdev_up_cmd.nontx_profile_idx` | 28 | 28 |  |
| `offsetof wmi_vdev_up_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_up_cmd.tx_vdev_bssid` | 20 | 20 |  |
| `offsetof wmi_vdev_up_cmd.vdev_assoc_id` | 8 | 8 |  |
| `offsetof wmi_vdev_up_cmd.vdev_bssid` | 12 | 12 |  |
| `offsetof wmi_vdev_up_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vht_rate_set.rx_max_rate` | 4 | 4 |  |
| `offsetof wmi_vht_rate_set.rx_mcs_set` | 8 | 8 |  |
| `offsetof wmi_vht_rate_set.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vht_rate_set.tx_max_mcs_nss` | 20 | 20 |  |
| `offsetof wmi_vht_rate_set.tx_max_rate` | 12 | 12 |  |
| `offsetof wmi_vht_rate_set.tx_mcs_set` | 16 | 16 |  |
| `sizeof wmi_mgmt_send_cmd` | 36 | 36 |  |
| `sizeof wmi_mgmt_tx_compl_event` | 20 | 20 |  |
| `sizeof wmi_peer_assoc_complete_cmd` | 248 | 248 |  |
| `sizeof wmi_peer_assoc_conf_event` | 12 | 12 |  |
| `sizeof wmi_peer_set_param_cmd` | 24 | 24 |  |
| `sizeof wmi_ppe_threshold` | 40 | 40 |  |
| `sizeof wmi_vdev_up_cmd` | 36 | 36 |  |
| `sizeof wmi_vht_rate_set` | 24 | 24 |  |
| `WMI_HOST_RC_CW40_FLAG` | 0x2 | 0x2 |  |
| `WMI_HOST_RC_DS_FLAG` | 0x1 | 0x1 |  |
| `WMI_HOST_RC_HT_FLAG` | 0x8 | 0x8 |  |
| `WMI_HOST_RC_RX_STBC_FLAG_S` | 0x6 | 0x6 |  |
| `WMI_HOST_RC_SGI_FLAG` | 0x4 | 0x4 |  |
| `WMI_HOST_RC_TS_FLAG` | 0x200 | 0x200 |  |
| `WMI_HOST_RC_TX_STBC_FLAG` | 0x20 | 0x20 |  |
| `WMI_MAX_EHTCAP_MAC_SIZE` | 0x2 | 0x2 |  |
| `WMI_MAX_EHTCAP_PHY_SIZE` | 0x3 | 0x3 |  |
| `WMI_MAX_NUM_SS` | 0x8 | 0x8 |  |
| `WMI_MGMT_SEND_DOWNLD_LEN` | 0x40 | 0x40 |  |
| `WMI_MGMT_TX_COMPLETION_EVENTID` | 0x7006 | 0x7006 |  |
| `WMI_MGMT_TX_SEND_CMDID` | 0x7008 | 0x7008 |  |
| `WMI_PEER_40MHZ` | 0x2000 | 0x2000 |  |
| `WMI_PEER_ASSOC_CMDID` | 0x6005 | 0x6005 |  |
| `WMI_PEER_ASSOC_CONF_EVENTID` | 0x6006 | 0x6006 |  |
| `WMI_PEER_AUTH` | 0x1 | 0x1 |  |
| `WMI_PEER_HT` | 0x1000 | 0x1000 |  |
| `WMI_PEER_LDPC` | 0x10000 | 0x10000 |  |
| `WMI_PEER_MIMO_PS_STATE` | 0x1 | 0x1 |  |
| `WMI_PEER_QOS` | 0x2 | 0x2 |  |
| `WMI_PEER_SET_PARAM_CMDID` | 0x6004 | 0x6004 |  |
| `WMI_PEER_SMPS_DYNAMIC` | 0x2 | 0x2 |  |
| `WMI_PEER_SMPS_PS_NONE` | 0x0 | 0x0 |  |
| `WMI_PEER_SMPS_STATIC` | 0x1 | 0x1 |  |
| `WMI_PEER_STBC` | 0x8000 | 0x8000 |  |
| `WMI_RX_STATUS_ERR_CRC` | 0x1 | 0x1 |  |
| `WMI_RX_STATUS_ERR_DECRYPT` | 0x8 | 0x8 |  |
| `WMI_RX_STATUS_ERR_KEY_CACHE_MISS` | 0x20 | 0x20 |  |
| `WMI_RX_STATUS_ERR_MIC` | 0x10 | 0x10 |  |
| `WMI_TAG_ARRAY_BYTE` | 0x11 | 0x11 |  |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 0x12 |  |
| `WMI_TAG_MGMT_TX_COMPL_EVENT` | 0x1A7 | 0x1A7 |  |
| `WMI_TAG_MGMT_TX_SEND_CMD` | 0x1A6 | 0x1A6 |  |
| `WMI_TAG_PEER_ASSOC_COMPLETE_CMD` | 0x65 | 0x65 |  |
| `WMI_TAG_PEER_ASSOC_CONF_EVENT` | 0x1B2 | 0x1B2 |  |
| `WMI_TAG_VDEV_UP_CMD` | 0x5C | 0x5C |  |
| `WMI_TAG_VHT_RATE_SET` | 0x66 | 0x66 |  |
| `WMI_VDEV_PARAM_SET_HEMU_MODE` | 0x8002 | 0x8002 |  |
| `WMI_VDEV_SET_PARAM_CMDID` | 0x5008 | 0x5008 |  |
| `WMI_VDEV_UP_CMDID` | 0x5005 | 0x5005 |  |

Расхождений по значениям: 0.
