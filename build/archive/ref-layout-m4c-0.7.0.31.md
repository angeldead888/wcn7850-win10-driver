# Сверка раскладки qwz/ath12k, набор m4c (0.7.0.31)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `ATH12K_HW_TXRX_NATIVE_WIFI` | 0x1 | 0x1 |  |
| `offsetof wmi_hw_mode_capabilities.hw_mode_config_type` | 12 | 12 |  |
| `offsetof wmi_hw_mode_capabilities.hw_mode_id` | 4 | 4 |  |
| `offsetof wmi_hw_mode_capabilities.phy_id_map` | 8 | 8 |  |
| `offsetof wmi_hw_mode_capabilities.tlv_header` | 0 | 0 |  |
| `offsetof wmi_mac_phy_capabilities.ampdu_density` | 20 | 20 |  |
| `offsetof wmi_mac_phy_capabilities.chainmask_table_id` | 192 | 192 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_info_2g` | 40 | 40 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_info_2g_ext` | 200 | 200 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_info_5g` | 72 | 72 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_info_5g_ext` | 204 | 204 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_info_internal` | 208 | 208 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_phy_info_2g` | 88 | 88 |  |
| `offsetof wmi_mac_phy_capabilities.he_cap_phy_info_5g` | 100 | 100 |  |
| `offsetof wmi_mac_phy_capabilities.he_ppet2g` | 112 | 112 |  |
| `offsetof wmi_mac_phy_capabilities.he_ppet5g` | 152 | 152 |  |
| `offsetof wmi_mac_phy_capabilities.he_supp_mcs_2g` | 44 | 44 |  |
| `offsetof wmi_mac_phy_capabilities.he_supp_mcs_5g` | 76 | 76 |  |
| `offsetof wmi_mac_phy_capabilities.high_2ghz_chan_freq` | 220 | 220 |  |
| `offsetof wmi_mac_phy_capabilities.high_5ghz_chan_freq` | 228 | 228 |  |
| `offsetof wmi_mac_phy_capabilities.ht_cap_info_2g` | 28 | 28 |  |
| `offsetof wmi_mac_phy_capabilities.ht_cap_info_5g` | 60 | 60 |  |
| `offsetof wmi_mac_phy_capabilities.hw_mode_id` | 0 | 0 |  |
| `offsetof wmi_mac_phy_capabilities.lmac_id` | 196 | 196 |  |
| `offsetof wmi_mac_phy_capabilities.low_2ghz_chan_freq` | 216 | 216 |  |
| `offsetof wmi_mac_phy_capabilities.low_5ghz_chan_freq` | 224 | 224 |  |
| `offsetof wmi_mac_phy_capabilities.max_bw_supported_2g` | 24 | 24 |  |
| `offsetof wmi_mac_phy_capabilities.max_bw_supported_5g` | 56 | 56 |  |
| `offsetof wmi_mac_phy_capabilities.nss_ratio` | 232 | 232 |  |
| `offsetof wmi_mac_phy_capabilities.pdev_and_hw_link_ids` | — | 4 | нет с одной стороны |
| `offsetof wmi_mac_phy_capabilities.pdev_id` | 4 | — | нет с одной стороны |
| `offsetof wmi_mac_phy_capabilities.phy_id` | 8 | 8 |  |
| `offsetof wmi_mac_phy_capabilities.rx_chain_mask_2g` | 52 | 52 |  |
| `offsetof wmi_mac_phy_capabilities.rx_chain_mask_5g` | 84 | 84 |  |
| `offsetof wmi_mac_phy_capabilities.supported_bands` | 16 | 16 |  |
| `offsetof wmi_mac_phy_capabilities.supported_flags` | 12 | 12 |  |
| `offsetof wmi_mac_phy_capabilities.tx_chain_mask_2g` | 48 | 48 |  |
| `offsetof wmi_mac_phy_capabilities.tx_chain_mask_5g` | 80 | 80 |  |
| `offsetof wmi_mac_phy_capabilities.vht_cap_info_2g` | 32 | 32 |  |
| `offsetof wmi_mac_phy_capabilities.vht_cap_info_5g` | 64 | 64 |  |
| `offsetof wmi_mac_phy_capabilities.vht_supp_mcs_2g` | 36 | 36 |  |
| `offsetof wmi_mac_phy_capabilities.vht_supp_mcs_5g` | 68 | 68 |  |
| `offsetof wmi_mac_phy_capabilities.wireless_modes` | 212 | 212 |  |
| `offsetof wmi_pdev_set_param_cmd.param_id` | 8 | 8 |  |
| `offsetof wmi_pdev_set_param_cmd.param_value` | 12 | 12 |  |
| `offsetof wmi_pdev_set_param_cmd.pdev_id` | 4 | 4 |  |
| `offsetof wmi_pdev_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_pdev_set_ps_mode_cmd.sta_ps_mode` | 8 | 8 |  |
| `offsetof wmi_pdev_set_ps_mode_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_pdev_set_ps_mode_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_service_ready_event.default_dbs_hw_mode_index` | 120 | 120 |  |
| `offsetof wmi_service_ready_event.fw_abi_vers` | 4 | 4 |  |
| `offsetof wmi_service_ready_event.fw_build_vers` | 0 | 0 |  |
| `offsetof wmi_service_ready_event.ht_cap_info` | 40 | 40 |  |
| `offsetof wmi_service_ready_event.hw_bd_id` | 80 | 80 |  |
| `offsetof wmi_service_ready_event.hw_bd_info` | 84 | 84 |  |
| `offsetof wmi_service_ready_event.hw_max_tx_power` | 56 | 56 |  |
| `offsetof wmi_service_ready_event.hw_min_tx_power` | 52 | 52 |  |
| `offsetof wmi_service_ready_event.max_bcn_ie_size` | 68 | 68 |  |
| `offsetof wmi_service_ready_event.max_frag_entry` | 32 | 32 |  |
| `offsetof wmi_service_ready_event.max_num_scan_channels` | 76 | 76 |  |
| `offsetof wmi_service_ready_event.max_supported_macs` | 104 | 104 |  |
| `offsetof wmi_service_ready_event.min_pkt_size_enable` | 64 | 64 |  |
| `offsetof wmi_service_ready_event.num_dbs_hw_modes` | 112 | 112 |  |
| `offsetof wmi_service_ready_event.num_mem_reqs` | 72 | 72 |  |
| `offsetof wmi_service_ready_event.num_msdu_desc` | 124 | 124 |  |
| `offsetof wmi_service_ready_event.num_rf_chains` | 36 | 36 |  |
| `offsetof wmi_service_ready_event.phy_capability` | 28 | 28 |  |
| `offsetof wmi_service_ready_event.sys_cap_info` | 60 | 60 |  |
| `offsetof wmi_service_ready_event.txrx_chainmask` | 116 | 116 |  |
| `offsetof wmi_service_ready_event.vht_cap_info` | 44 | 44 |  |
| `offsetof wmi_service_ready_event.vht_supp_mcs` | 48 | 48 |  |
| `offsetof wmi_service_ready_event.wmi_fw_sub_feat_caps` | 108 | 108 |  |
| `offsetof wmi_soc_hal_reg_capabilities.num_phy` | 0 | 0 |  |
| `offsetof wmi_soc_mac_phy_hw_mode_caps.num_chainmask_tables` | 4 | 4 |  |
| `offsetof wmi_soc_mac_phy_hw_mode_caps.num_hw_modes` | 0 | 0 |  |
| `offsetof wmi_sta_powersave_mode_cmd.sta_ps_mode` | 8 | 8 |  |
| `offsetof wmi_sta_powersave_mode_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_sta_powersave_mode_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_sta_powersave_param_cmd.param` | 8 | 8 |  |
| `offsetof wmi_sta_powersave_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_sta_powersave_param_cmd.value` | 12 | 12 |  |
| `offsetof wmi_sta_powersave_param_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_create_cmd.mbssid_flags` | 32 | 32 |  |
| `offsetof wmi_vdev_create_cmd.mbssid_tx_vdev_id` | 36 | 36 |  |
| `offsetof wmi_vdev_create_cmd.num_cfg_txrx_streams` | 24 | 24 |  |
| `offsetof wmi_vdev_create_cmd.pdev_id` | 28 | 28 |  |
| `offsetof wmi_vdev_create_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_create_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_create_cmd.vdev_macaddr` | 16 | 16 |  |
| `offsetof wmi_vdev_create_cmd.vdev_stats_id` | 44 | 44 |  |
| `offsetof wmi_vdev_create_cmd.vdev_stats_id_valid` | 40 | 40 |  |
| `offsetof wmi_vdev_create_cmd.vdev_subtype` | 12 | 12 |  |
| `offsetof wmi_vdev_create_cmd.vdev_type` | 8 | 8 |  |
| `offsetof wmi_vdev_set_param_cmd.param_id` | 8 | 8 |  |
| `offsetof wmi_vdev_set_param_cmd.param_value` | 12 | 12 |  |
| `offsetof wmi_vdev_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_set_param_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_txrx_streams.band` | 4 | 4 |  |
| `offsetof wmi_vdev_txrx_streams.supported_rx_streams` | 12 | 12 |  |
| `offsetof wmi_vdev_txrx_streams.supported_tx_streams` | 8 | 8 |  |
| `offsetof wmi_vdev_txrx_streams.tlv_header` | 0 | 0 |  |
| `sizeof wmi_hw_mode_capabilities` | 16 | 16 |  |
| `sizeof wmi_mac_phy_capabilities` | 236 | 236 |  |
| `sizeof wmi_pdev_set_param_cmd` | 16 | 16 |  |
| `sizeof wmi_pdev_set_ps_mode_cmd` | 12 | 12 |  |
| `sizeof wmi_service_ready_event` | 128 | 128 |  |
| `sizeof wmi_soc_hal_reg_capabilities` | 4 | 4 |  |
| `sizeof wmi_soc_mac_phy_hw_mode_caps` | 8 | 8 |  |
| `sizeof wmi_sta_powersave_mode_cmd` | 12 | 12 |  |
| `sizeof wmi_sta_powersave_param_cmd` | 16 | 16 |  |
| `sizeof wmi_vdev_create_cmd` | 48 | 48 |  |
| `sizeof wmi_vdev_set_param_cmd` | 16 | 16 |  |
| `sizeof wmi_vdev_txrx_streams` | 16 | 16 |  |
| `TLV_HDR_SIZE` | 0x4 | 0x4 |  |
| `WMI_HOST_HW_MODE_DBS` | 0x1 | 0x1 |  |
| `WMI_HOST_HW_MODE_DBS_OR_SBS` | 0x5 | 0x5 |  |
| `WMI_HOST_HW_MODE_DBS_OR_SBS_PRI` | 0x2 | 0x2 |  |
| `WMI_HOST_HW_MODE_DBS_PRI` | 0x1 | 0x1 |  |
| `WMI_HOST_HW_MODE_DBS_SBS_PRI` | 0x0 | 0x0 |  |
| `WMI_HOST_HW_MODE_MAX` | 0x6 | 0x6 |  |
| `WMI_HOST_HW_MODE_SBS_PASSIVE_PRI` | 0x4 | 0x4 |  |
| `WMI_HOST_HW_MODE_SBS_PRI` | 0x3 | 0x3 |  |
| `WMI_HOST_HW_MODE_SINGLE` | 0x0 | 0x0 |  |
| `WMI_HOST_HW_MODE_SINGLE_PRI` | 0x5 | 0x5 |  |
| `WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP` | 0x1 | — | нет с одной стороны |
| `WMI_HOST_WLAN_2G_CAP` | 0x1 | — | нет с одной стороны |
| `WMI_HOST_WLAN_5G_CAP` | 0x2 | — | нет с одной стороны |
| `WMI_NUM_SUPPORTED_BAND_MAX` | 0x2 | 0x2 |  |
| `WMI_PDEV_PARAM_RX_CHAIN_MASK` | 0x2 | 0x2 |  |
| `WMI_PDEV_PARAM_TX_CHAIN_MASK` | 0x1 | 0x1 |  |
| `WMI_PDEV_PARAM_TXPOWER_LIMIT2G` | 0x3 | 0x3 |  |
| `WMI_PDEV_PARAM_TXPOWER_LIMIT5G` | 0x4 | 0x4 |  |
| `WMI_PDEV_SET_PARAM_CMDID` | 0x4003 | 0x4003 |  |
| `WMI_STA_POWERSAVE_MODE_CMDID` | 0x9001 | 0x9001 |  |
| `WMI_STA_POWERSAVE_PARAM_CMDID` | 0x9002 | 0x9002 |  |
| `WMI_STA_PS_MODE_DISABLED` | 0x0 | 0x0 |  |
| `WMI_STA_PS_PARAM_PSPOLL_COUNT` | 0x2 | 0x2 |  |
| `WMI_STA_PS_PARAM_RX_WAKE_POLICY` | 0x0 | 0x0 |  |
| `WMI_STA_PS_PARAM_TX_WAKE_THRESHOLD` | 0x1 | 0x1 |  |
| `WMI_STA_PS_PSPOLL_COUNT_NO_MAX` | 0x0 | 0x0 |  |
| `WMI_STA_PS_RX_WAKE_POLICY_WAKE` | 0x0 | 0x0 |  |
| `WMI_STA_PS_TX_WAKE_THRESHOLD_ALWAYS` | 0x1 | 0x1 |  |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 0x12 |  |
| `WMI_TAG_HW_MODE_CAPABILITIES` | 0x211 | 0x211 |  |
| `WMI_TAG_MAC_PHY_CAPABILITIES` | 0x210 | 0x210 |  |
| `WMI_TAG_SERVICE_READY_EVENT` | 0x20 | 0x20 |  |
| `WMI_TAG_SERVICE_READY_EXT_EVENT` | 0x1AC | 0x1AC |  |
| `WMI_TAG_SOC_HAL_REG_CAPABILITIES` | 0x214 | 0x214 |  |
| `WMI_TAG_SOC_MAC_PHY_HW_MODE_CAPS` | 0x212 | 0x212 |  |
| `WMI_TAG_STA_POWERSAVE_MODE_CMD` | 0x6C | 0x6C |  |
| `WMI_TAG_STA_POWERSAVE_PARAM_CMD` | 0x6D | 0x6D |  |
| `WMI_TAG_VDEV_CREATE_CMD` | 0x56 | 0x56 |  |
| `WMI_TAG_VDEV_SET_PARAM_CMD` | 0x5F | 0x5F |  |
| `WMI_TAG_VDEV_TXRX_STREAMS` | 0x19B | 0x19B |  |
| `WMI_TLV_SERVICE_MBSS_PARAM_IN_VDEV_START_SUPPORT` | 0xFD | 0xFD |  |
| `WMI_TPC_CHAINMASK_CONFIG_BAND_2G` | 0x0 | 0x0 |  |
| `WMI_TPC_CHAINMASK_CONFIG_BAND_5G` | 0x1 | 0x1 |  |
| `WMI_VDEV_CREATE_CMDID` | 0x5001 | 0x5001 |  |
| `WMI_VDEV_PARAM_NSS` | 0x22 | 0x22 |  |
| `WMI_VDEV_PARAM_RTS_THRESHOLD` | 0x1 | 0x1 |  |
| `WMI_VDEV_PARAM_RX_DECAP_TYPE` | 0x5B | 0x5B |  |
| `WMI_VDEV_PARAM_TX_ENCAP_TYPE` | 0x30 | 0x30 |  |
| `WMI_VDEV_SET_PARAM_CMDID` | 0x5008 | 0x5008 |  |
| `WMI_VDEV_SUBTYPE_NONE` | 0x0 | 0x0 |  |
| `WMI_VDEV_TYPE_STA` | 0x2 | 0x2 |  |

Не найдено в ath12k: `WMI_HOST_WLAN_2G_CAP`, `WMI_HOST_WLAN_5G_CAP`, `WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP`

Расхождений по значениям: 0.
