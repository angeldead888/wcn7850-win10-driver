# Сверка раскладки qwz/ath12k, набор m5a2 (0.7.0.35)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `DP_BA_WIN_SZ_MAX` | 0x100 | 0x400 | **≠** |
| `DP_RX_HASH_ENABLE` | 0x1 | 0x1 |  |
| `HAL_DESC_HDR_INFO0_BUF_TYPE` | 0xF0 | 0xF0 |  |
| `HAL_DESC_HDR_INFO0_DBG_RESERVED` | 0xFFFFFF00 | 0xFFFFFF00 |  |
| `HAL_DESC_HDR_INFO0_OWNER` | 0xF | 0xF |  |
| `HAL_DESC_REO_NON_QOS_TID` | 0x10 | 0x10 |  |
| `HAL_DESC_REO_OWNED` | 0x4 | 0x4 |  |
| `HAL_DESC_REO_QUEUE_DESC` | 0x8 | 0x8 |  |
| `HAL_DESC_REO_QUEUE_EXT_DESC` | 0x9 | 0x9 |  |
| `HAL_INVALID_PEERID` | 0xFFFF | 0x3FFF | **≠** |
| `HAL_LINK_DESC_ALIGN` | 0x80 | 0x80 |  |
| `HAL_RX_REO_QUEUE_INFO0_AC` | 0x60 | 0x60 |  |
| `HAL_RX_REO_QUEUE_INFO0_ASSOC_LNK_DESC_COUNTER` | 0x6 | 0x6 |  |
| `HAL_RX_REO_QUEUE_INFO0_BA_WINDOW_SIZE` | 0x1FF800 | 0x1FF800 |  |
| `HAL_RX_REO_QUEUE_INFO0_IGNORE_AMPDU_FLG` | 0x8000000 | 0x8000000 |  |
| `HAL_RX_REO_QUEUE_INFO0_PN_CHECK` | 0x200000 | 0x200000 |  |
| `HAL_RX_REO_QUEUE_INFO0_PN_SIZE` | 0x6000000 | 0x6000000 |  |
| `HAL_RX_REO_QUEUE_INFO0_RETRY` | 0x100 | 0x100 |  |
| `HAL_RX_REO_QUEUE_INFO0_VLD` | 0x1 | 0x1 |  |
| `HAL_RX_REO_QUEUE_INFO1_SSN` | 0x1FFE | 0x1FFE |  |
| `HAL_RX_REO_QUEUE_INFO1_SVLD` | 0x1 | 0x1 |  |
| `HAL_RX_REO_QUEUE_RX_QUEUE_NUMBER` | 0xFFFF | 0xFFFF |  |
| `HTT_T2H_MSG_TYPE` | 0xFF | 0xFF |  |
| `HTT_T2H_MSG_TYPE_PEER_MAP` | 0x3 | 0x3 |  |
| `HTT_T2H_MSG_TYPE_PEER_MAP2` | 0x1E | 0x1E |  |
| `HTT_T2H_MSG_TYPE_PEER_UNMAP` | 0x4 | 0x4 |  |
| `HTT_T2H_MSG_TYPE_PEER_UNMAP2` | 0x1F | 0x1F |  |
| `HTT_T2H_PEER_MAP_INFO_PEER_ID` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_T2H_PEER_MAP_INFO_VDEV_ID` | 0xFF00 | 0xFF00 |  |
| `HTT_T2H_PEER_MAP_INFO1_HW_PEER_ID` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_T2H_PEER_MAP_INFO1_MAC_ADDR_H16` | 0xFFFF | 0xFFFF |  |
| `HTT_T2H_PEER_MAP_INFO2_AST_HASH_VAL` | 0xFFFF | 0xFFFF |  |
| `offsetof hal_desc_header.info0` | 0 | 0 |  |
| `offsetof hal_rx_reo_queue.desc_hdr` | 0 | 0 |  |
| `offsetof hal_rx_reo_queue.ext_desc` | 128 | 128 |  |
| `offsetof hal_rx_reo_queue.info0` | 8 | 8 |  |
| `offsetof hal_rx_reo_queue.info1` | 12 | 12 |  |
| `offsetof hal_rx_reo_queue.info2` | 88 | 92 | **≠** |
| `offsetof hal_rx_reo_queue.info3` | 92 | 96 | **≠** |
| `offsetof hal_rx_reo_queue.info4` | 96 | 100 | **≠** |
| `offsetof hal_rx_reo_queue.info5` | 112 | 116 | **≠** |
| `offsetof hal_rx_reo_queue.last_rx_dequeue_timestamp` | 36 | 36 |  |
| `offsetof hal_rx_reo_queue.last_rx_enqueue_timestamp` | 32 | 32 |  |
| `offsetof hal_rx_reo_queue.next_aging_queue` | 40 | 40 |  |
| `offsetof hal_rx_reo_queue.pn` | 16 | 16 |  |
| `offsetof hal_rx_reo_queue.prev_aging_queue` | 48 | 48 |  |
| `offsetof hal_rx_reo_queue.processed_mpdus` | 100 | 104 | **≠** |
| `offsetof hal_rx_reo_queue.processed_msdus` | 104 | 108 | **≠** |
| `offsetof hal_rx_reo_queue.processed_total_bytes` | 108 | 112 | **≠** |
| `offsetof hal_rx_reo_queue.rsvd` | 116 | 120 | **≠** |
| `offsetof hal_rx_reo_queue.rx_bitmap` | 56 | 56 |  |
| `offsetof hal_rx_reo_queue.rx_queue_num` | 4 | 4 |  |
| `offsetof hal_rx_reo_queue_ext.desc_hdr` | 0 | 0 |  |
| `offsetof hal_rx_reo_queue_ext.mpdu_link` | 8 | 8 |  |
| `offsetof hal_rx_reo_queue_ext.rsvd` | 4 | 4 |  |
| `offsetof htt_t2h_peer_map_event.info` | 0 | 0 |  |
| `offsetof htt_t2h_peer_map_event.info1` | 8 | 8 |  |
| `offsetof htt_t2h_peer_map_event.info2` | 12 | 12 |  |
| `offsetof htt_t2h_peer_map_event.mac_addr_l32` | 4 | 4 |  |
| `offsetof wmi_mac_addr.addr` | 0 | 0 |  |
| `offsetof wmi_peer_create_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_peer_create_cmd.peer_type` | 16 | 16 |  |
| `offsetof wmi_peer_create_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_create_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_peer_create_mlo_params.flags` | 4 | 4 |  |
| `offsetof wmi_peer_create_mlo_params.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.ba_window_size` | 36 | 36 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.ba_window_size_valid` | 32 | 32 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.queue_no` | 28 | 28 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.queue_ptr_hi` | 24 | 24 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.queue_ptr_lo` | 20 | 20 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.tid` | 16 | 16 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_reorder_queue_setup_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_peer_set_param_cmd.param_id` | 16 | 16 |  |
| `offsetof wmi_peer_set_param_cmd.param_value` | 20 | 20 |  |
| `offsetof wmi_peer_set_param_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_peer_set_param_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_set_param_cmd.vdev_id` | 4 | 4 |  |
| `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_0` | 0xDDBEEF | — | нет с одной стороны |
| `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_1` | 0xADBEEF | — | нет с одной стороны |
| `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_2` | 0xBDBEEF | — | нет с одной стороны |
| `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_3` | 0xCDBEEF | — | нет с одной стороны |
| `sizeof hal_desc_header` | 4 | 4 |  |
| `sizeof hal_rx_reo_queue` | 128 | 128 |  |
| `sizeof hal_rx_reo_queue_ext` | 128 | 128 |  |
| `sizeof htt_t2h_peer_map_event` | 16 | 16 |  |
| `sizeof wmi_mac_addr` | 8 | 8 |  |
| `sizeof wmi_peer_create_cmd` | 20 | 20 |  |
| `sizeof wmi_peer_create_mlo_params` | 8 | 8 |  |
| `sizeof wmi_peer_reorder_queue_setup_cmd` | 40 | 40 |  |
| `sizeof wmi_peer_set_param_cmd` | 24 | 24 |  |
| `TLV_HDR_SIZE` | 0x4 | 0x4 |  |
| `WMI_PDEV_HW_MODE_TRANSITION_EVENTID` | 0x4011 | 0x4011 |  |
| `WMI_PEER_CREATE_CMDID` | 0x6001 | 0x6001 |  |
| `WMI_PEER_REORDER_QUEUE_SETUP_CMDID` | 0x6013 | 0x6013 |  |
| `WMI_PEER_SET_DEFAULT_ROUTING` | 0x13 | 0x13 |  |
| `WMI_PEER_SET_PARAM_CMDID` | 0x6004 | 0x6004 |  |
| `WMI_PEER_TYPE_DEFAULT` | 0x0 | 0x0 |  |
| `WMI_TAG_ARRAY_STRUCT` | 0x12 | 0x12 |  |
| `WMI_TAG_MLO_PEER_CREATE_PARAMS` | 0x3D5 | 0x3D5 |  |
| `WMI_TAG_PEER_CREATE_CMD` | 0x61 | 0x61 |  |
| `WMI_TAG_PEER_SET_PARAM_CMD` | 0x64 | 0x64 |  |
| `WMI_TAG_REORDER_QUEUE_SETUP_CMD` | 0x225 | 0x225 |  |

Не найдено в ath12k: `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_0`, `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_1`, `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_2`, `REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_3`

Расхождений по значениям: 10.
