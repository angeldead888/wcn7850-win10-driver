# Константы M4 из qwz (скрипт tools/m4-symbols.ps1)

Значение посчитано по `qwzreg.h`, сверено с ath12k `wmi.h`. «—» — символа в ath12k нет или он не числовой. Строки qwz.c — место использования.

## qwz_wmi_pdev_set_param (qwz.c:16839-16873)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_PDEV_SET_PARAM_CMD` | 0x52 | 1257 | 0x52 | 16853 |
| `WMI_PDEV_SET_PARAM_CMDID` | 0x4003 | 310 | 0x4003 | 16859 |

## qwz_wmi_send_dfs_phyerr_offload_enable_cmd (qwz.c:16951-16987)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMD` | 0x250 | 1767 | 0x250 | 16966 |
| `WMI_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMDID` | 0xA005 | 453 | 0xA005 | 16972 |

## qwz_dp_tx_htt_h2t_ppdu_stats_req (qwz.c:13894-13928)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `HTT_H2T_MSG_TYPE_PPDU_STATS_CFG` | 0x11 | 12550 | — | 13913 |

## qwz_wmi_send_scan_chan_list_cmd (qwz.c:16990-17118)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_SCAN_CHAN_LIST_CMD` | 0x4F | 1254 | 0x4F | 17025 |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 1200 | 0x12 | 17042 |
| `WMI_TAG_CHANNEL` | 0x50 | 1255 | 0x50 | 17051 |
| `WMI_SCAN_CHAN_LIST_CMDID` | 0x3003 | 303 | 0x3003 | 17101 |
| `WMI_SCAN_CHAN_LIST` | — | — | — | 17104 |

## qwz_wmi_pdev_lro_cfg (qwz.c:16876-16911)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_LRO_INFO_CMD` | 0x1AA | 1601 | 0x1AA | 16889 |
| `WMI_LRO_CONFIG_CMDID` | 0x1D010 | 570 | 0x1D010 | 16897 |

## qwz_wmi_vdev_create (qwz.c:18313-18392)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_VDEV_CREATE_CMD` | 0x56 | 1261 | 0x56 | 18337 |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 1200 | 0x12 | 18356 |
| `WMI_TAG_VDEV_TXRX_STREAMS` | 0x19B | 1586 | 0x19B | 18363 |
| `WMI_VDEV_CREATE_CMDID` | 0x5001 | 377 | 0x5001 | 18377 |

## qwz_wmi_vdev_set_param_cmd (qwz.c:18395-18430)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_VDEV_SET_PARAM_CMD` | 0x5F | 1270 | 0x5F | 18409 |
| `WMI_VDEV_SET_PARAM_CMDID` | 0x5008 | 384 | 0x5008 | 18416 |

## qwz_wmi_set_sta_ps_param (qwz.c:18207-18244)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_STA_POWERSAVE_PARAM_CMD` | 0x6D | 1284 | 0x6D | 18222 |
| `WMI_STA_POWERSAVE_PARAM_CMDID` | 0x9002 | 447 | 0x9002 | 18229 |

## qwz_wmi_pdev_set_ps_mode (qwz.c:16914-16948)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_STA_POWERSAVE_MODE_CMD` | 0x6C | 1283 | 0x6C | 16929 |
| `WMI_STA_POWERSAVE_MODE_CMDID` | 0x9001 | 446 | 0x9001 | 16934 |

## qwz_mac_op_start (qwz.c:21624-21737)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_PDEV_PARAM_PMF_QOS` | 0x22 | 935 | 0x22 | 21630 |
| `WMI_PDEV_PARAM_DYNAMIC_BW` | 0xA | 911 | 0xA | 21638 |
| `WMI_PDEV_PARAM_ARP_AC_OVERRIDE` | 0x23 | 936 | 0x23 | 21646 |
| `WMI_PDEV_PARAM_MESH_MCAST_ENABLE` | 0x8F | 1044 | 0x8F | 21669 |
| `WMI_PDEV_PARAM_IDLE_PS_CONFIG` | 0x2C | 945 | 0x2C | 21718 |

## qwz_mac_op_add_interface (qwz.c:22123-22378)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_VDEV_TYPE_STA` | 0x2 | 5168 | 0x2 | 22189 |
| `WMI_VDEV_TYPE_AP` | 0x1 | 5167 | 0x1 | 22196 |
| `WMI_VDEV_TYPE_MONITOR` | 0x4 | 5170 | 0x4 | 22199 |
| `WMI_VDEV_PARAM_NSS` | 0x22 | 1084 | 0x22 | 22241 |
| `WMI_STA_PS_PARAM_RX_WAKE_POLICY` | 0x0 | 5184 | 0x0 | 22273 |
| `WMI_STA_PS_RX_WAKE_POLICY_WAKE` | 0x0 | 5413 | 0x0 | 22274 |
| `WMI_STA_PS_PARAM_TX_WAKE_THRESHOLD` | 0x1 | 5185 | 0x1 | 22283 |
| `WMI_STA_PS_TX_WAKE_THRESHOLD_ALWAYS` | 0x1 | 5235 | 0x1 | 22284 |
| `WMI_STA_PS_PARAM_PSPOLL_COUNT` | 0x2 | 5186 | 0x2 | 22294 |
| `WMI_STA_PS_PSPOLL_COUNT_NO_MAX` | 0x0 | 5251 | 0x0 | 22295 |
| `WMI_STA_PS_MODE_DISABLED` | 0x0 | 3679 | 0x0 | 22305 |
| `WMI_TLV_SERVICE_11D_OFFLOAD` | 0x76 | 2082 | 0x76 | 22312 |
| `WMI_VDEV_PARAM_RTS_THRESHOLD` | 0x1 | 1051 | 0x1 | 22334 |

## qwz_mac_txpower_recalc (qwz.c:21579-21621)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_PDEV_PARAM_TXPOWER_LIMIT2G` | 0x3 | 904 | 0x3 | 21598 |
| `WMI_PDEV_PARAM_TXPOWER_LIMIT5G` | 0x4 | 905 | 0x4 | 21606 |

## qwz_mac_op_update_vif_offload (qwz.c:21788-21823)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_VDEV_PARAM_TX_ENCAP_TYPE` | 0x30 | 1098 | 0x30 | 21794 |
| `WMI_VDEV_PARAM_RX_DECAP_TYPE` | 0x5B | 1141 | 0x5B | 21808 |

## qwz_wmi_send_scan_start_cmd (qwz.c:17234-17434)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_START_SCAN_CMD` | 0x4D | 1252 | 0x4D | 17295 |
| `WMI_TAG_ARRAY_UINT32` | 0x10 | 1198 | 0x10 | 17330 |
| `WMI_TAG_ARRAY_FIXED_STRUCT` | 0x13 | 1201 | 0x13 | 17342 |
| `WMI_TAG_ARRAY_BYTE` | 0x11 | 1199 | 0x11 | 17378 |
| `WMI_START_SCAN_CMDID` | 0x3001 | 301 | 0x3001 | 17421 |

## qwz_wmi_send_scan_stop_cmd (qwz.c:17437-17488)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_STOP_SCAN_CMD` | 0x4E | 1253 | 0x4E | 17452 |
| `WMI_SCAN_STOP_ALL` | 0x4000000 | 3600 | 0x4000000 | 17462 |
| `WMI_SCAN_STOP_ONE` | 0x0 | 3598 | 0x0 | 17468 |
| `WMI_STOP_SCAN_CMDID` | 0x3002 | 302 | 0x3002 | 17476 |

## qwz_scan_event (qwz.c:11574-11638)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_SCAN_EVENT_STARTED` | 0x1 | 3373 | 0x1 | 11607 |
| `WMI_SCAN_EVENT_COMPLETED` | 0x2 | 3374 | 0x2 | 11610 |
| `WMI_SCAN_EVENT_BSS_CHANNEL` | 0x4 | 3375 | 0x4 | 11613 |
| `WMI_SCAN_EVENT_FOREIGN_CHAN` | 0x8 | 3376 | 0x8 | 11616 |
| `WMI_SCAN_EVENT_START_FAILED` | 0x40 | 3380 | 0x40 | 11619 |
| `WMI_SCAN_EVENT_DEQUEUED` | 0x10 | 3377 | 0x10 | 11624 |
| `WMI_SCAN_EVENT_PREEMPTED` | 0x20 | 3379 | 0x20 | 11627 |
| `WMI_SCAN_EVENT_RESTARTED` | 0x80 | 3381 | 0x80 | 11628 |
| `WMI_SCAN_EVENT_FOREIGN_CHAN_EXIT` | 0x100 | 3382 | 0x100 | 11629 |

## qwz_mgmt_rx_event (qwz.c:11852-11966)

Констант по шаблону нет.

## qwz_reg_chan_list_event (qwz.c:11212-11360)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_REG_CHAN_LIST_CC_ID` | 0x0 | 4359 | — | 11230 |
| `WMI_REG_CURRENT_MAX_AP_TYPE` | 0x3 | 4440 | 0x3 | 11349 |
| `WMI_REG_MAX_CLIENT_TYPE` | 0x2 | 4466 | 0x2 | 11353 |

## qwz_pull_reg_chan_list_ext_update_ev (qwz.c:10926-11062)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_REG_CHAN_LIST_CC_EXT_EVENT` | 0x3AA | 1954 | 0x3AA | 10946 |
| `WMI_TAG_MAX` | 0x3DA | 1958 | 0x444 **≠** | 10950 |

## qwz_wmi_tlv_op_rx (qwz.c:12226-12376)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_SERVICE_READY_EVENTID` | 0x1 | 688 | 0x1 | 12238 |
| `WMI_SERVICE_READY_EXT_EVENTID` | 0x4009 | 700 | 0x4009 | 12241 |
| `WMI_SERVICE_READY_EXT2_EVENTID` | 0x4022 | 725 | 0x4022 | 12244 |
| `WMI_REG_CHAN_LIST_CC_EVENTID` | 0x3A001 | 882 | 0x3A001 | 12247 |
| `WMI_REG_CHAN_LIST_CC_ID` | 0x0 | 4359 | — | 12248 |
| `WMI_REG_CHAN_LIST_CC_EXT_EVENTID` | 0x3A003 | 884 | 0x3A003 | 12250 |
| `WMI_REG_CHAN_LIST_CC_EXT_ID` | 0x1 | 4360 | — | 12251 |
| `WMI_READY_EVENTID` | 0x2 | 689 | 0x2 | 12253 |
| `WMI_PEER_DELETE_RESP_EVENTID` | 0x6007 | 740 | 0x6007 | 12256 |
| `WMI_VDEV_START_RESP_EVENTID` | 0x5001 | 726 | 0x5001 | 12259 |
| `WMI_OFFLOAD_BCN_TX_STATUS_EVENTID` | 0x7004 | 763 | 0x7004 | 12263 |
| `WMI_VDEV_STOPPED_EVENTID` | 0x5002 | 727 | 0x5002 | 12267 |
| `WMI_MGMT_RX_EVENTID` | 0x7001 | 760 | 0x7001 | 12270 |
| `WMI_MGMT_TX_COMPLETION_EVENTID` | 0x7006 | 765 | 0x7006 | 12274 |
| `WMI_SCAN_EVENTID` | 0x3001 | 691 | 0x3001 | 12277 |
| `WMI_PEER_STA_KICKOUT_EVENTID` | 0x6001 | 734 | 0x6001 | 12281 |
| `WMI_ROAM_EVENTID` | 0xB001 | 774 | 0xB001 | 12285 |
| `WMI_CHAN_INFO_EVENTID` | 0x4002 | 693 | 0x4002 | 12288 |
| `WMI_PDEV_BSS_CHAN_INFO_EVENTID` | 0x4019 | 716 | 0x4019 | 12292 |
| `WMI_VDEV_INSTALL_KEY_COMPLETE_EVENTID` | 0x5003 | 728 | 0x5003 | 12296 |
| `WMI_SERVICE_AVAILABLE_EVENTID` | 0x3 | 690 | 0x3 | 12299 |
| `WMI_PEER_ASSOC_CONF_EVENTID` | 0x6006 | 739 | 0x6006 | 12302 |
| `WMI_UPDATE_STATS_EVENTID` | 0x1D004 | 814 | 0x1D004 | 12305 |
| `WMI_PDEV_CTL_FAILSAFE_CHECK_EVENTID` | 0x401D | 720 | 0x401D | 12309 |
| `WMI_PDEV_CSA_SWITCH_COUNT_STATUS_EVENTID` | 0x4016 | 713 | 0x4016 | 12312 |
| `WMI_PDEV_UTF_EVENTID` | 0x1D002 | 812 | 0x1D002 | 12315 |
| `WMI_PDEV_TEMPERATURE_EVENTID` | 0x4008 | 699 | 0x4008 | 12318 |
| `WMI_PDEV_DMA_RING_BUF_RELEASE_EVENTID` | 0x401C | 719 | 0x401C | 12321 |
| `WMI_HOST_FILS_DISCOVERY_EVENTID` | 0x700A | 769 | 0x700A | 12324 |
| `WMI_OFFLOAD_PROB_RESP_TX_STATUS_EVENTID` | 0x7005 | 764 | 0x7005 | 12327 |
| `WMI_OBSS_COLOR_COLLISION_DETECTION_EVENTID` | 0x2A001 | 868 | 0x2A001 | 12330 |
| `WMI_TWT_ADD_DIALOG_EVENTID` | 0x3E003 | 895 | 0x3E003 | 12333 |
| `WMI_PDEV_DFS_RADAR_DETECTION_EVENTID` | 0xA001 | 808 | 0xA001 | 12336 |
| `WMI_VDEV_DELETE_RESP_EVENTID` | 0x5006 | 731 | 0x5006 | 12339 |
| `WMI_WOW_WAKEUP_HOST_EVENTID` | 0x13001 | 782 | 0x13001 | 12342 |
| `WMI_11D_NEW_COUNTRY_EVENTID` | 0x3A002 | 883 | 0x3A002 | 12345 |
| `WMI_DIAG_EVENTID` | 0x1D011 | 827 | 0x1D011 | 12349 |
| `WMI_PEER_STA_PS_STATECHG_EVENTID` | 0x600A | 743 | 0x600A | 12353 |
| `WMI_GTK_OFFLOAD_STATUS_EVENTID` | 0x19001 | 804 | 0x19001 | 12356 |
| `WMI_UPDATE_FW_MEM_DUMP_EVENTID` | 0x16005 | 792 | 0x16005 | 12360 |
| `WMI_PDEV_SET_HW_MODE_RESP_EVENTID` | 0x4010 | 707 | 0x4010 | 12363 |
| `WMI_WLAN_FREQ_AVOID_EVENTID` | 0x1D00A | 820 | 0x1D00A | 12367 |

## qwz_dp_tx_htt_srng_setup (qwz.c:13786-13891)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `HTT_H2T_MSG_TYPE_SRING_SETUP` | 0xB | 12547 | — | 13817 |

## qwz_dp_tx_htt_rx_filter_setup (qwz.c:13931-14025)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `HTT_H2T_MSG_TYPE_RX_RING_SELECTION_CFG` | 0xC | 12548 | — | 13959 |

## qwz_dp_rx_htt_setup (qwz.c:14114-14153)

Констант по шаблону нет.

## qwz_dp_htt_htc_t2h_msg_handler (qwz.c:13145-13225)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `HTT_T2H_MSG_TYPE_VERSION_CONF` | 0x0 | 13293 | — | 13161 |
| `HTT_T2H_MSG_TYPE_PEER_MAP` | 0x3 | 13294 | — | 13169 |
| `HTT_T2H_MSG_TYPE_PEER_MAP2` | 0x1E | 13299 | — | 13180 |
| `HTT_T2H_MSG_TYPE_PEER_UNMAP` | 0x4 | 13295 | — | 13196 |
| `HTT_T2H_MSG_TYPE_PEER_UNMAP2` | 0x1F | 13300 | — | 13197 |
| `HTT_T2H_MSG_TYPE_PPDU_STATS_IND` | 0x1D | 13301 | — | 13203 |
| `HTT_T2H_MSG_TYPE_EXT_STATS_CONF` | 0x1C | 13302 | — | 13206 |
| `HTT_T2H_MSG_TYPE_PKTLOG` | 0x8 | 13297 | — | 13209 |
| `HTT_T2H_MSG_TYPE_BKPRESSURE_EVENT_IND` | 0x24 | 13303 | — | 13212 |
| `HTT_T2H_MSG_TYPE_PRIMARY_LINK_PEER_MIGRATE_IND` | 0x30 | 13304 | — | 13216 |

## qwz_pull_scan_ev (qwz.c:11422-11451)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_SCAN_EVENT` | 0x24 | 1207 | 0x24 | 11434 |
| `WMI_TAG_MAX` | 0x3DA | 1958 | 0x444 **≠** | 11437 |

## qwz_wmi_tlv_mgmt_rx_parse (qwz.c:11762-11779)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_TAG_MGMT_RX_HDR` | 0x2C | 1215 | 0x2C | 11768 |
| `WMI_TAG_ARRAY_BYTE` | 0x11 | 1199 | 0x11 | 11771 |

## qwz_pull_mgmt_rx_params_tlv (qwz.c:11782-11849)

Констант по шаблону нет.

## qwz_wmi_start_scan_init (qwz.c:23849-23880)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_SCAN_PRIORITY_MEDIUM` | 0x2 | 3366 | 0x2 | 23854 |
| `WMI_SCAN_PRIORITY_LOW` | 0x1 | 3365 | 0x1 | 23856 |
| `WMI_SCAN_EVENT_STARTED` | 0x1 | 3373 | 0x1 | 23869 |
| `WMI_SCAN_EVENT_COMPLETED` | 0x2 | 3374 | 0x2 | 23870 |
| `WMI_SCAN_EVENT_BSS_CHANNEL` | 0x4 | 3375 | 0x4 | 23870 |
| `WMI_SCAN_EVENT_FOREIGN_CHAN` | 0x8 | 3376 | 0x8 | 23871 |
| `WMI_SCAN_EVENT_DEQUEUED` | 0x10 | 3377 | 0x10 | 23871 |
| `WMI_SCAN_CHAN_STAT_EVENT` | 0x10 | 3435 | 0x10 | 23872 |

## qwz_set_antenna (qwz.c:21360-21399)

| Символ | qwz | qwzreg.h | ath12k | qwz.c |
|---|---|---|---|---|
| `WMI_PDEV_PARAM_TX_CHAIN_MASK` | 0x1 | 902 | 0x1 | 21374 |
| `WMI_PDEV_PARAM_RX_CHAIN_MASK` | 0x2 | 903 | 0x2 | 21384 |

## qwz_pull_mac_phy_cap_svc_ready_ext (qwz.c:9734-9857)

Констант по шаблону нет.

## qwz_wmi_tlv_hw_mode_caps (qwz.c:9954-9992)

Констант по шаблону нет.

## WMI события по id (обратный поиск)

Имя найдено перебором всех `*_EVENTID` с вычисленным значением; ручной подсчёт по enum не используется.

| Id | qwz | qwzreg.h | ath12k | wmi.h |
|---|---|---|---|---|
| 0x3001 | `WMI_SCAN_EVENTID` | 691 | `WMI_SCAN_EVENTID` | 723 |
| 0x4002 | `WMI_CHAN_INFO_EVENTID` | 693 | `WMI_CHAN_INFO_EVENTID` | 725 |
| 0x4010 | `WMI_PDEV_SET_HW_MODE_RESP_EVENTID` | 707 | `WMI_PDEV_SET_HW_MODE_RESP_EVENTID` | 739 |
| 0x4011 | `WMI_PDEV_HW_MODE_TRANSITION_EVENTID` | 708 | `WMI_PDEV_HW_MODE_TRANSITION_EVENTID` | 740 |
| 0x5001 | `WMI_VDEV_START_RESP_EVENTID` | 726 | `WMI_VDEV_START_RESP_EVENTID` | 762 |
| 0x601A | `WMI_PEER_CREATE_CONF_EVENTID` | 759 | — | — |
| 0x7001 | `WMI_MGMT_RX_EVENTID` | 760 | `WMI_MGMT_RX_EVENTID` | 793 |
| 0x1D00A | `WMI_WLAN_FREQ_AVOID_EVENTID` | 820 | `WMI_WLAN_FREQ_AVOID_EVENTID` | 857 |
| 0x1D011 | `WMI_DIAG_EVENTID` | 827 | `WMI_DIAG_EVENTID` | 864 |

Расхождений qwz/ath12k: 2.
