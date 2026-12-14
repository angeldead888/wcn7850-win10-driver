# Сверка раскладки qwz/ath12k, набор m4b (0.7.0.28)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `ATH12K_IPV4_TH_SEED_SIZE` | 0x5 | 0x5 |  |
| `ATH12K_IPV6_TH_SEED_SIZE` | 0xB | 0xB |  |
| `HTT_H2T_MSG_TYPE_PPDU_STATS_CFG` | 0x11 | 0x11 |  |
| `HTT_PPDU_STATS_CFG_MSG_TYPE` | 0xFF | 0xFF |  |
| `HTT_PPDU_STATS_CFG_PDEV_ID` | 0xFE00 | 0xFE00 |  |
| `HTT_PPDU_STATS_CFG_SOC_STATS` | 0x100 | 0x100 |  |
| `HTT_PPDU_STATS_CFG_TLV_TYPE_BITMASK` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_PPDU_STATS_TAG_DEFAULT` | 0xE67 | 0xE67 |  |
| `HTT_T2H_MSG_TYPE` | 0xFF | 0xFF |  |
| `MODE_11A` | 0x0 | 0x0 |  |
| `MODE_11G` | 0x1 | 0x1 |  |
| `MODE_11NA_HT20` | 0x4 | 0x4 |  |
| `MODE_11NG_HT20` | 0x5 | 0x5 |  |
| `offsetof ath12k_wmi_pdev_lro_config_cmd.lro_enable` | 4 | 4 |  |
| `offsetof ath12k_wmi_pdev_lro_config_cmd.pdev_id` | 76 | 76 |  |
| `offsetof ath12k_wmi_pdev_lro_config_cmd.res` | 8 | 8 |  |
| `offsetof ath12k_wmi_pdev_lro_config_cmd.th_4` | 12 | 12 |  |
| `offsetof ath12k_wmi_pdev_lro_config_cmd.th_6` | 32 | 32 |  |
| `offsetof ath12k_wmi_pdev_lro_config_cmd.tlv_header` | 0 | 0 |  |
| `offsetof htt_ppdu_stats_cfg_cmd.msg` | 0 | 0 |  |
| `offsetof wmi_channel.band_center_freq1` | 8 | 8 |  |
| `offsetof wmi_channel.band_center_freq2` | 12 | 12 |  |
| `offsetof wmi_channel.info` | 16 | 16 |  |
| `offsetof wmi_channel.mhz` | 4 | 4 |  |
| `offsetof wmi_channel.reg_info_1` | 20 | 20 |  |
| `offsetof wmi_channel.reg_info_2` | 24 | 24 |  |
| `offsetof wmi_channel.tlv_header` | 0 | 0 |  |
| `offsetof wmi_cmd_hdr.cmd_id` | 0 | 0 |  |
| `offsetof wmi_dfs_phyerr_offload_cmd.pdev_id` | 4 | 4 |  |
| `offsetof wmi_dfs_phyerr_offload_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_pdev_set_param_cmd.param_id` | 8 | 8 |  |
| `offsetof wmi_pdev_set_param_cmd.param_value` | 12 | 12 |  |
| `offsetof wmi_pdev_set_param_cmd.pdev_id` | 4 | 4 |  |
| `offsetof wmi_pdev_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_scan_chan_list_cmd.flags` | 8 | 8 |  |
| `offsetof wmi_scan_chan_list_cmd.num_scan_chans` | 4 | 4 |  |
| `offsetof wmi_scan_chan_list_cmd.pdev_id` | 12 | 12 |  |
| `offsetof wmi_scan_chan_list_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_tlv.header` | 0 | 0 |  |
| `offsetof wmi_tlv.value` | 4 | 4 |  |
| `sizeof ath12k_wmi_pdev_lro_config_cmd` | 80 | 80 |  |
| `sizeof htt_ppdu_stats_cfg_cmd` | 4 | 4 |  |
| `sizeof wmi_channel` | 28 | 28 |  |
| `sizeof wmi_cmd_hdr` | 4 | 4 |  |
| `sizeof wmi_dfs_phyerr_offload_cmd` | 8 | 8 |  |
| `sizeof wmi_pdev_set_param_cmd` | 16 | 16 |  |
| `sizeof wmi_scan_chan_list_cmd` | 16 | 16 |  |
| `sizeof wmi_tlv` | 4 | 4 |  |
| `TLV_HDR_SIZE` | 0x4 | 0x4 |  |
| `WMI_APPEND_TO_EXISTING_CHAN_LIST_FLAG` | 0x1 | 0x1 |  |
| `WMI_CHAN_INFO_ALLOW_HE` | 0x20000 | 0x20000 |  |
| `WMI_CHAN_INFO_ALLOW_HT` | 0x800 | 0x800 |  |
| `WMI_CHAN_INFO_ALLOW_VHT` | 0x1000 | 0x1000 |  |
| `WMI_CHAN_INFO_DFS` | 0x400 | 0x400 |  |
| `WMI_CHAN_INFO_HALF_RATE` | 0x4000 | 0x4000 |  |
| `WMI_CHAN_INFO_MODE` | 0x3F | 0x3F |  |
| `WMI_CHAN_INFO_PASSIVE` | 0x80 | 0x80 |  |
| `WMI_CHAN_INFO_PSC` | 0x40000 | 0x40000 |  |
| `WMI_CHAN_INFO_QUARTER_RATE` | 0x8000 | 0x8000 |  |
| `WMI_CHAN_REG_INFO1_MAX_PWR` | 0xFF00 | 0xFF00 |  |
| `WMI_CHAN_REG_INFO1_MAX_REG_PWR` | 0xFF0000 | 0xFF0000 |  |
| `WMI_CHAN_REG_INFO1_MIN_PWR` | 0xFF | 0xFF |  |
| `WMI_CHAN_REG_INFO1_REG_CLS` | 0xFF000000 | 0xFF000000 |  |
| `WMI_CHAN_REG_INFO2_ANT_MAX` | 0xFF | 0xFF |  |
| `WMI_CHAN_REG_INFO2_MAX_TX_PWR` | 0xFF00 | 0xFF00 |  |
| `WMI_CMD_HDR_CMD_ID` | 0xFFFFFF | 0xFFFFFF |  |
| `WMI_LRO_CONFIG_CMDID` | 0x1D010 | 0x1D010 |  |
| `WMI_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMDID` | 0xA005 | 0xA005 |  |
| `WMI_PDEV_ID_SOC` | 0x0 | 0x0 |  |
| `WMI_PDEV_PARAM_ARP_AC_OVERRIDE` | 0x23 | 0x23 |  |
| `WMI_PDEV_PARAM_DYNAMIC_BW` | 0xA | 0xA |  |
| `WMI_PDEV_PARAM_IDLE_PS_CONFIG` | 0x2C | 0x2C |  |
| `WMI_PDEV_PARAM_MESH_MCAST_ENABLE` | 0x8F | 0x8F |  |
| `WMI_PDEV_PARAM_PMF_QOS` | 0x22 | 0x22 |  |
| `WMI_PDEV_SET_PARAM_CMDID` | 0x4003 | 0x4003 |  |
| `WMI_SCAN_CHAN_LIST_CMDID` | 0x3003 | 0x3003 |  |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 0x12 |  |
| `WMI_TAG_CHANNEL` | 0x50 | 0x50 |  |
| `WMI_TAG_LRO_INFO_CMD` | 0x1AA | 0x1AA |  |
| `WMI_TAG_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMD` | 0x250 | 0x250 |  |
| `WMI_TAG_PDEV_SET_PARAM_CMD` | 0x52 | 0x52 |  |
| `WMI_TAG_SCAN_CHAN_LIST_CMD` | 0x4F | 0x4F |  |
| `WMI_TLV_LEN` | 0xFFFF | 0xFFFF |  |
| `WMI_TLV_TAG` | 0xFFFF0000 | 0xFFFF0000 |  |

Расхождений по значениям: 0.
