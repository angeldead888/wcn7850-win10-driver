<#
  Сверка раскладки HTT/RX для M4a: qwz (qwzreg.h + qwzvar.h) против ath12k (dp_htt.h, hal.h,
  wifi7/hal_rx_desc.h, dp.h). Из заголовков вырезаются только нужные #define/enum/struct
  (с зависимостями), компилируются MSVC в отдельные программы, печатаются sizeof/offsetof и
  значения макросов. Ничего из вывода не копируется в драйвер, кроме чисел.
    powershell -ExecutionPolicy Bypass -File tools\ref-layout.ps1 -IncludeRoot G: -Version 0.7.0.27
  Требует собранной среды eWDK (cl.exe) и смонтированного ISO для um\x64.
#>
param([Parameter(Mandatory)][string]$IncludeRoot, [string]$Version = '0.7.0.27', [ValidateSet('m4a', 'm4b', 'm4c', 'm4d', 'm5a1', 'm5a2', 'm5b', 'm5c1', 'm5c2', 'm5c3', 'm6', 'm7')][string]$Set = 'm4a',
      [string]$Work = "$env:TEMP\wcn-ref-layout")
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)

$sides = [ordered]@{
    qwz    = @('build\m2-reference\qwzreg.h', 'build\m2-reference\qwzvar.h')
    ath12k = @('build\ath12k-reference\dp_htt.h', 'build\ath12k-reference\hal.h', 'build\ath12k-reference\dp.h',
               'build\ath12k-reference\wifi7_hal_rx_desc.h', 'build\ath12k-reference\wifi7_hal.h',
               'build\ath12k-reference\wifi7_hal_desc.h')
}
$structs = 'htt_srng_setup_cmd', 'htt_rx_ring_selection_cfg_cmd', 'hal_rx_desc_wcn7850',
           'rx_msdu_end_qcn9274', 'rx_mpdu_start_qcn9274', 'rx_pkt_hdr_tlv', 'hal_wbm_buffer_ring',
           'hal_reo_entrance_ring'
$fields = @{
    htt_srng_setup_cmd = 'info0', 'ring_base_addr_lo', 'ring_base_addr_hi', 'info1',
        'ring_head_off32_remote_addr_lo', 'ring_head_off32_remote_addr_hi', 'ring_tail_off32_remote_addr_lo',
        'ring_tail_off32_remote_addr_hi', 'ring_msi_addr_lo', 'ring_msi_addr_hi', 'msi_data', 'intr_info', 'info2'
    htt_rx_ring_selection_cfg_cmd = 'info0', 'info1', 'pkt_type_en_flags0', 'pkt_type_en_flags1',
        'pkt_type_en_flags2', 'pkt_type_en_flags3', 'rx_filter_tlv', 'rx_packet_offset', 'rx_mpdu_offset',
        'rx_msdu_offset', 'rx_attn_offset'
    hal_rx_desc_wcn7850 = 'msdu_end_tag', 'msdu_end', 'rx_padding0', 'mpdu_start_tag', 'mpdu_start', 'pkt_hdr_tlv', 'msdu_payload'
}
$macros = 'HTT_H2T_MSG_TYPE_VERSION_REQ', 'HTT_H2T_MSG_TYPE_SRING_SETUP', 'HTT_H2T_MSG_TYPE_RX_RING_SELECTION_CFG',
    'HTT_T2H_MSG_TYPE_VERSION_CONF',
    'HTT_SRNG_SETUP_CMD_INFO0_MSG_TYPE', 'HTT_SRNG_SETUP_CMD_INFO0_PDEV_ID', 'HTT_SRNG_SETUP_CMD_INFO0_RING_ID',
    'HTT_SRNG_SETUP_CMD_INFO0_RING_TYPE', 'HTT_SRNG_SETUP_CMD_INFO1_RING_SIZE', 'HTT_SRNG_SETUP_CMD_INFO1_RING_ENTRY_SIZE',
    'HTT_SRNG_SETUP_CMD_INFO1_RING_LOOP_CNT_DIS', 'HTT_SRNG_SETUP_CMD_INFO1_RING_FLAGS_MSI_SWAP',
    'HTT_SRNG_SETUP_CMD_INFO1_RING_FLAGS_HOST_FW_SWAP', 'HTT_SRNG_SETUP_CMD_INFO1_RING_FLAGS_TLV_SWAP',
    'HTT_SRNG_SETUP_CMD_INTR_INFO_BATCH_COUNTER_THRESH', 'HTT_SRNG_SETUP_CMD_INTR_INFO_SW_INTR_MODE',
    'HTT_SRNG_SETUP_CMD_INTR_INFO_INTR_TIMER_THRESH', 'HTT_SRNG_SETUP_CMD_INFO2_INTR_LOW_THRESH',
    'HTT_SRNG_SETUP_CMD_INFO2_PRE_FETCH_TIMER_CFG', 'HTT_SRNG_SETUP_CMD_INFO2_RESPONSE_REQUIRED',
    'HTT_RX_RING_SELECTION_CFG_CMD_INFO0_MSG_TYPE', 'HTT_RX_RING_SELECTION_CFG_CMD_INFO0_PDEV_ID',
    'HTT_RX_RING_SELECTION_CFG_CMD_INFO0_RING_ID', 'HTT_RX_RING_SELECTION_CFG_CMD_INFO0_SS',
    'HTT_RX_RING_SELECTION_CFG_CMD_INFO0_PS', 'HTT_RX_RING_SELECTION_CFG_CMD_INFO0_OFFSET_VALID',
    'HTT_RX_RING_SELECTION_CFG_CMD_INFO1_BUF_SIZE',
    'HTT_RX_RING_SELECTION_CFG_RX_PACKET_OFFSET', 'HTT_RX_RING_SELECTION_CFG_RX_HEADER_OFFSET',
    'HTT_RX_RING_SELECTION_CFG_RX_MPDU_END_OFFSET', 'HTT_RX_RING_SELECTION_CFG_RX_MPDU_START_OFFSET',
    'HTT_RX_RING_SELECTION_CFG_RX_MSDU_END_OFFSET', 'HTT_RX_RING_SELECTION_CFG_RX_MSDU_START_OFFSET',
    'HTT_RX_RING_SELECTION_CFG_RX_ATTENTION_OFFSET',
    'HTT_RX_FILTER_TLV_FLAGS_MPDU_START', 'HTT_RX_FILTER_TLV_FLAGS_RX_PACKET', 'HTT_RX_FILTER_TLV_FLAGS_MSDU_END',
    'HTT_RX_FP_CTRL_PKT_FILTER_TLV_FLAGS2_BAR', 'HTT_RX_FP_DATA_PKT_FILTER_TLV_FLASG3_MCAST',
    'HTT_RX_FP_DATA_PKT_FILTER_TLV_FLASG3_UCAST', 'HTT_RX_FP_DATA_PKT_FILTER_TLV_FLASG3_NULL_DATA',
    'HTT_SW_TO_HW_RING', 'HTT_HW_TO_SW_RING', 'HTT_SW_TO_SW_RING',
    'HTT_RXDMA_HOST_BUF_RING', 'HTT_HOST1_TO_FW_RXBUF_RING', 'HTT_RXDMA_NON_MONITOR_DEST_RING',
    'HAL_SRNG_RING_ID_DMAC_CMN_ID_START', 'HAL_SRNG_SW2RXDMA_BUF0', 'HAL_SRNG_SW2RXDMA_BUF1',
    'HAL_SRNG_RING_ID_PMAC1_ID_START', 'HAL_SRNG_RING_ID_WMAC1_SW2RXDMA0_BUF', 'HAL_SRNG_RING_ID_WMAC1_SW2RXDMA1_BUF',
    'HAL_SRNG_RING_ID_WMAC1_RXDMA2SW0', 'HAL_SRNG_RINGS_PER_PMAC', 'HAL_SRNG_NUM_PMAC_RINGS', 'HAL_SRNG_RING_ID_MAX',
    'HAL_RXDMA_RING_MAX_SIZE_BE', 'HAL_RX_BE_PKT_HDR_TLV_LEN', 'RX_BE_PADDING0_BYTES',
    'HAL_ADDR_LSB_REG_MASK', 'HAL_ADDR_MSB_REG_SHIFT', 'HAL_RING_BASE_ALIGN',
    'DP_RXDMA_BUF_RING_SIZE', 'DP_RXDMA_REFILL_RING_SIZE', 'DP_RXDMA_ERR_DST_RING_SIZE', 'DP_RX_MAC_BUF_RING_SIZE',
    'DP_RX_BUFFER_SIZE', 'DP_RX_BUFFER_ALIGN_SIZE'
$aliases = @{}
$exprs = $null   # computed values: name -> C expression
if ($Set -eq 'm4b') {
    $sides.ath12k = @('build\ath12k-reference\wmi.h', 'build\ath12k-reference\dp_htt.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    # ath12k renamed struct wmi_channel; the layout is compared under the qwz name.
    $aliases = @{ ath12k = @{ 'wmi_channel' = 'ath12k_wmi_channel_params' } }
    $structs = 'wmi_cmd_hdr', 'wmi_tlv', 'wmi_pdev_set_param_cmd', 'wmi_dfs_phyerr_offload_cmd',
               'wmi_scan_chan_list_cmd', 'wmi_channel', 'ath12k_wmi_pdev_lro_config_cmd', 'htt_ppdu_stats_cfg_cmd'
    $fields = @{}
    $macros = 'WMI_CMD_HDR_CMD_ID', 'TLV_HDR_SIZE', 'WMI_TLV_TAG', 'WMI_TLV_LEN', 'WMI_PDEV_ID_SOC',
        'WMI_TAG_ARRAY_STRUCT', 'WMI_TAG_PDEV_SET_PARAM_CMD', 'WMI_PDEV_SET_PARAM_CMDID',
        'WMI_PDEV_PARAM_PMF_QOS', 'WMI_PDEV_PARAM_DYNAMIC_BW', 'WMI_PDEV_PARAM_ARP_AC_OVERRIDE',
        'WMI_PDEV_PARAM_MESH_MCAST_ENABLE', 'WMI_PDEV_PARAM_IDLE_PS_CONFIG',
        'WMI_TAG_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMD', 'WMI_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMDID',
        'WMI_TAG_SCAN_CHAN_LIST_CMD', 'WMI_TAG_CHANNEL', 'WMI_SCAN_CHAN_LIST_CMDID',
        'WMI_APPEND_TO_EXISTING_CHAN_LIST_FLAG',
        'WMI_CHAN_INFO_MODE', 'WMI_CHAN_INFO_PASSIVE', 'WMI_CHAN_INFO_DFS', 'WMI_CHAN_INFO_ALLOW_HT',
        'WMI_CHAN_INFO_ALLOW_VHT', 'WMI_CHAN_INFO_ALLOW_HE', 'WMI_CHAN_INFO_HALF_RATE', 'WMI_CHAN_INFO_QUARTER_RATE',
        'WMI_CHAN_INFO_PSC', 'WMI_CHAN_REG_INFO1_MIN_PWR', 'WMI_CHAN_REG_INFO1_MAX_PWR',
        'WMI_CHAN_REG_INFO1_MAX_REG_PWR', 'WMI_CHAN_REG_INFO1_REG_CLS', 'WMI_CHAN_REG_INFO2_ANT_MAX',
        'WMI_CHAN_REG_INFO2_MAX_TX_PWR', 'MODE_11A', 'MODE_11G', 'MODE_11NA_HT20', 'MODE_11NG_HT20',
        'WMI_TAG_LRO_INFO_CMD', 'WMI_LRO_CONFIG_CMDID', 'ATH12K_IPV4_TH_SEED_SIZE', 'ATH12K_IPV6_TH_SEED_SIZE',
        'HTT_H2T_MSG_TYPE_PPDU_STATS_CFG', 'HTT_PPDU_STATS_CFG_MSG_TYPE', 'HTT_PPDU_STATS_CFG_SOC_STATS',
        'HTT_PPDU_STATS_CFG_PDEV_ID', 'HTT_PPDU_STATS_CFG_TLV_TYPE_BITMASK', 'HTT_PPDU_STATS_TAG_DEFAULT',
        'HTT_T2H_MSG_TYPE'
}
if ($Set -eq 'm5a1') {
    $sides.ath12k = @('build\ath12k-reference\wmi.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    $aliases = @{ ath12k = @{ 'wmi_ssid' = 'ath12k_wmi_ssid_params'; 'wmi_channel' = 'ath12k_wmi_channel_params' } }
    $structs = 'wmi_vdev_start_request_cmd', 'wmi_ssid', 'wmi_channel', 'wmi_vdev_start_resp_event', 'wmi_vdev_set_param_cmd'
    $fields = @{}
    $macros = 'WMI_VDEV_START_REQUEST_CMDID', 'WMI_VDEV_START_RESP_EVENTID', 'WMI_VDEV_SET_PARAM_CMDID',
        'WMI_TAG_VDEV_START_REQUEST_CMD', 'WMI_TAG_CHANNEL', 'WMI_TAG_ARRAY_STRUCT', 'WMI_TAG_VDEV_START_RESPONSE_EVENT',
        'WMI_TAG_VDEV_SET_PARAM_CMD', 'WMI_VDEV_PARAM_BEACON_INTERVAL', 'WMI_VDEV_PARAM_MGMT_RATE', 'WMI_VDEV_PARAM_BEACON_RATE',
        'WMI_VDEV_START_LDPC_RX_ENABLED', 'WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP', 'WMI_VDEV_START_RESPONSE_STATUS_SUCCESS',
        'WMI_VDEV_START_RESP_EVENT', 'MODE_11A', 'MODE_11G', 'MODE_11B', 'MODE_11NA_HT20', 'MODE_11NG_HT20',
        'MODE_11NA_HT40', 'MODE_11NG_HT40', 'WMI_CHAN_INFO_MODE', 'WMI_CHAN_INFO_PASSIVE', 'WMI_CHAN_INFO_ALLOW_HT',
        'WMI_CHAN_REG_INFO1_MAX_PWR', 'WMI_CHAN_REG_INFO1_MAX_REG_PWR', 'WMI_CHAN_REG_INFO2_ANT_MAX',
        'WMI_CHAN_REG_INFO2_MAX_TX_PWR', 'ATH12K_RC_VERSION_OFFSET', 'ATH12K_RC_NSS_OFFSET', 'ATH12K_RC_PREAMBLE_OFFSET',
        'WMI_RATE_PREAMBLE_OFDM', 'WMI_RATE_PREAMBLE_CCK', 'ATH12K_HW_RATE_CCK_LP_1M', 'ATH12K_HW_RATE_CCK_LP_2M',
        'ATH12K_HW_RATE_CCK_LP_5_5M', 'ATH12K_HW_RATE_CCK_LP_11M', 'ATH12K_HW_RATE_OFDM_6M', 'ATH12K_HW_RATE_OFDM_9M',
        'ATH12K_HW_RATE_OFDM_12M', 'ATH12K_HW_RATE_OFDM_18M', 'ATH12K_HW_RATE_OFDM_24M', 'ATH12K_HW_RATE_OFDM_36M',
        'ATH12K_HW_RATE_OFDM_48M', 'ATH12K_HW_RATE_OFDM_54M'
}
if ($Set -eq 'm5a2') {
    # PEER_CREATE -> PEER_MAP, DEFAULT_ROUTING, REORDER_QUEUE_SETUP with the REO queue descriptor.
    $sides.ath12k = @('build\ath12k-reference\wmi.h', 'build\ath12k-reference\dp_htt.h', 'build\ath12k-reference\dp.h',
                      'build\ath12k-reference\hal.h', 'build\ath12k-reference\wifi7_hal_desc.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h', 'build\m2-reference\qwzvar.h')
    $aliases = @{ ath12k = @{ 'wmi_mac_addr' = 'ath12k_wmi_mac_addr_params' } }
    $structs = 'wmi_mac_addr', 'wmi_peer_create_cmd', 'wmi_peer_create_mlo_params', 'wmi_peer_set_param_cmd',
               'wmi_peer_reorder_queue_setup_cmd', 'htt_t2h_peer_map_event', 'hal_desc_header', 'hal_rx_reo_queue',
               'hal_rx_reo_queue_ext'
    $fields = @{ wmi_mac_addr = @('addr') }
    $macros = 'TLV_HDR_SIZE', 'WMI_PEER_CREATE_CMDID', 'WMI_PEER_SET_PARAM_CMDID', 'WMI_PEER_REORDER_QUEUE_SETUP_CMDID',
        'WMI_PDEV_HW_MODE_TRANSITION_EVENTID', 'WMI_TAG_PEER_CREATE_CMD', 'WMI_TAG_ARRAY_STRUCT',
        'WMI_TAG_MLO_PEER_CREATE_PARAMS', 'WMI_TAG_PEER_SET_PARAM_CMD', 'WMI_TAG_REORDER_QUEUE_SETUP_CMD',
        'WMI_PEER_TYPE_DEFAULT', 'WMI_PEER_SET_DEFAULT_ROUTING', 'DP_RX_HASH_ENABLE', 'DP_BA_WIN_SZ_MAX',
        'HAL_INVALID_PEERID', 'HAL_LINK_DESC_ALIGN', 'HAL_DESC_REO_OWNED', 'HAL_DESC_REO_QUEUE_DESC',
        'HAL_DESC_REO_QUEUE_EXT_DESC', 'HAL_DESC_REO_NON_QOS_TID', 'HAL_DESC_HDR_INFO0_OWNER',
        'HAL_DESC_HDR_INFO0_BUF_TYPE', 'HAL_DESC_HDR_INFO0_DBG_RESERVED', 'REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_0',
        'REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_1', 'REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_2',
        'REO_QUEUE_DESC_MAGIC_DEBUG_PATTERN_3', 'HAL_RX_REO_QUEUE_RX_QUEUE_NUMBER', 'HAL_RX_REO_QUEUE_INFO0_VLD',
        'HAL_RX_REO_QUEUE_INFO0_ASSOC_LNK_DESC_COUNTER', 'HAL_RX_REO_QUEUE_INFO0_AC', 'HAL_RX_REO_QUEUE_INFO0_RETRY',
        'HAL_RX_REO_QUEUE_INFO0_BA_WINDOW_SIZE', 'HAL_RX_REO_QUEUE_INFO0_PN_CHECK', 'HAL_RX_REO_QUEUE_INFO0_PN_SIZE',
        'HAL_RX_REO_QUEUE_INFO0_IGNORE_AMPDU_FLG', 'HAL_RX_REO_QUEUE_INFO1_SVLD', 'HAL_RX_REO_QUEUE_INFO1_SSN',
        'HTT_T2H_MSG_TYPE', 'HTT_T2H_MSG_TYPE_PEER_MAP', 'HTT_T2H_MSG_TYPE_PEER_UNMAP', 'HTT_T2H_MSG_TYPE_PEER_MAP2',
        'HTT_T2H_MSG_TYPE_PEER_UNMAP2', 'HTT_T2H_PEER_MAP_INFO_VDEV_ID', 'HTT_T2H_PEER_MAP_INFO_PEER_ID',
        'HTT_T2H_PEER_MAP_INFO1_MAC_ADDR_H16', 'HTT_T2H_PEER_MAP_INFO1_HW_PEER_ID',
        'HTT_T2H_PEER_MAP_INFO2_AST_HASH_VAL'
}
if ($Set -eq 'm5b') {
    # MGMT_TX_SEND / MGMT_TX_COMPLETION, PEER_ASSOC / PEER_ASSOC_CONF, VDEV_UP.
    $sides.ath12k = @('build\ath12k-reference\wmi.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    $aliases = @{ ath12k = @{
        'wmi_mac_addr'      = 'ath12k_wmi_mac_addr_params'
        'wmi_ppe_threshold' = 'ath12k_wmi_ppe_threshold_params'
        'wmi_vht_rate_set'  = 'ath12k_wmi_vht_rate_set_params' } }
    $structs = 'wmi_mgmt_send_cmd', 'wmi_mgmt_tx_compl_event', 'wmi_peer_assoc_complete_cmd', 'wmi_ppe_threshold',
               'wmi_vht_rate_set', 'wmi_peer_assoc_conf_event', 'wmi_vdev_up_cmd', 'wmi_peer_set_param_cmd'
    $fields = @{ wmi_ppe_threshold = @('numss_m1', 'ppet16_ppet8_ru3_ru0') }
    $macros = 'WMI_MGMT_TX_SEND_CMDID', 'WMI_MGMT_TX_COMPLETION_EVENTID', 'WMI_PEER_ASSOC_CMDID',
        'WMI_PEER_ASSOC_CONF_EVENTID', 'WMI_VDEV_UP_CMDID', 'WMI_VDEV_SET_PARAM_CMDID', 'WMI_PEER_SET_PARAM_CMDID',
        'WMI_TAG_MGMT_TX_SEND_CMD', 'WMI_TAG_MGMT_TX_COMPL_EVENT', 'WMI_TAG_PEER_ASSOC_COMPLETE_CMD',
        'WMI_TAG_PEER_ASSOC_CONF_EVENT', 'WMI_TAG_VHT_RATE_SET', 'WMI_TAG_VDEV_UP_CMD', 'WMI_TAG_ARRAY_BYTE',
        'WMI_TAG_ARRAY_STRUCT', 'WMI_VDEV_PARAM_SET_HEMU_MODE', 'WMI_PEER_MIMO_PS_STATE', 'WMI_PEER_SMPS_PS_NONE',
        'WMI_PEER_SMPS_STATIC', 'WMI_PEER_SMPS_DYNAMIC', 'WMI_MGMT_SEND_DOWNLD_LEN', 'WMI_MAX_NUM_SS',
        'WMI_MAX_EHTCAP_MAC_SIZE', 'WMI_MAX_EHTCAP_PHY_SIZE', 'WMI_PEER_AUTH', 'WMI_PEER_QOS', 'WMI_PEER_HT',
        'WMI_PEER_40MHZ', 'WMI_PEER_STBC', 'WMI_PEER_LDPC', 'WMI_HOST_RC_DS_FLAG', 'WMI_HOST_RC_CW40_FLAG',
        'WMI_HOST_RC_SGI_FLAG', 'WMI_HOST_RC_HT_FLAG', 'WMI_HOST_RC_TX_STBC_FLAG', 'WMI_HOST_RC_RX_STBC_FLAG_S',
        'WMI_HOST_RC_TS_FLAG', 'MODE_11A', 'MODE_11NA_HT40', 'WMI_RX_STATUS_ERR_CRC', 'WMI_RX_STATUS_ERR_DECRYPT',
        'WMI_RX_STATUS_ERR_MIC', 'WMI_RX_STATUS_ERR_KEY_CACHE_MISS'
}
if ($Set -eq 'm5c1') {
    $sides.ath12k = @('build\ath12k-reference\wmi.h', 'build\ath12k-reference\hal.h', 'build\ath12k-reference\dp.h', 'build\ath12k-reference\dp_rx.h',
                      'build\ath12k-reference\wifi7_hal_rx_desc.h', 'build\ath12k-reference\wifi7_hal.h', 'build\ath12k-reference\wifi7_hal_desc.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h', 'build\m2-reference\qwzvar.h')
    $structs = 'hal_rx_desc_wcn7850', 'rx_msdu_end_qcn9274', 'rx_mpdu_start_qcn9274', 'rx_pkt_hdr_tlv', 'hal_reo_dest_ring',
               'rx_mpdu_desc', 'rx_msdu_desc', 'ath12k_buffer_addr', 'wmi_peer_set_param_cmd'
    $fields = @{ hal_rx_desc_wcn7850 = @('msdu_end_tag', 'msdu_end', 'rx_padding0', 'mpdu_start_tag', 'mpdu_start', 'pkt_hdr_tlv', 'msdu_payload')
                 rx_msdu_end_qcn9274 = @('info5', 'info10', 'info11', 'phy_meta_data', 'info13', 'info14')
                 rx_mpdu_start_qcn9274 = @('info2', 'sw_peer_id', 'info4', 'frame_ctrl', 'addr1', 'addr2', 'addr3')
                 hal_reo_dest_ring = @('buf_addr_info', 'rx_mpdu_info', 'rx_msdu_info', 'buf_va_lo', 'buf_va_hi', 'info0') }
    $macros = 'WMI_PEER_SET_PARAM_CMDID', 'WMI_TAG_PEER_SET_PARAM_CMD', 'WMI_PEER_AUTHORIZE', 'RX_BE_PADDING0_BYTES', 'DP_RX_BUFFER_SIZE',
        'BUFFER_ADDR_INFO1_ADDR', 'BUFFER_ADDR_INFO1_RET_BUF_MGR', 'BUFFER_ADDR_INFO1_SW_COOKIE',
        'HAL_REO_DEST_RING_INFO0_BUFFER_TYPE', 'HAL_REO_DEST_RING_INFO0_PUSH_REASON', 'HAL_REO_DEST_RING_INFO0_ERROR_CODE',
        'HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED', 'HAL_REO_DEST_RING_PUSH_REASON_ROUTING_INSTRUCTION',
        'HAL_REO_DEST_RING_BUFFER_TYPE_MSDU', 'HAL_RX_BUF_RBM_SW1_BM', 'RX_MSDU_DESC_INFO0_FIRST_MSDU_IN_MPDU',
        'RX_MSDU_DESC_INFO0_LAST_MSDU_IN_MPDU', 'RX_MSDU_DESC_INFO0_MSDU_CONTINUATION', 'RX_MPDU_DESC_META_DATA_PEER_ID',
        'RX_MSDU_END_INFO5_L3_HDR_PADDING', 'RX_MSDU_END_INFO5_FIRST_MSDU', 'RX_MSDU_END_INFO5_LAST_MSDU',
        'RX_MSDU_END_INFO10_MSDU_LENGTH', 'RX_MSDU_END_INFO11_DECAP_FORMAT', 'RX_MSDU_END_INFO13_FCS_ERR',
        'RX_MSDU_END_INFO13_DECRYPT_ERR', 'RX_MSDU_END_INFO13_TKIP_MIC_ERR', 'RX_MSDU_END_INFO13_A_MSDU_ERROR',
        'RX_MSDU_END_INFO13_OVERFLOW_ERR', 'RX_MSDU_END_INFO13_MSDU_LEN_ERR', 'RX_MSDU_END_INFO13_MPDU_LEN_ERR',
        'RX_MSDU_END_INFO14_MSDU_DONE', 'RX_MPDU_START_INFO2_TID', 'RX_MPDU_START_INFO4_MPDU_FCTRL_VALID',
        'RX_MPDU_START_INFO4_MPDU_SEQ_NUM', 'DP_RX_DECAP_TYPE_RAW', 'DP_RX_DECAP_TYPE_NATIVE_WIFI',
        'DP_RX_DECAP_TYPE_ETHERNET2_DIX', 'HAL_SRNG_RING_ID_REO2SW0', 'HAL_SRNG_RING_ID_REO2SW1',
        'HAL_SRNG_RING_ID_REO2SW4', 'HAL_SRNG_RING_ID_WBM2SW3_RELEASE'
}
if ($Set -eq 'm6') {
    # VDEV_INSTALL_KEY and its completion, PEER_AUTHORIZE, the cipher numbers.
    $sides.ath12k = @('build\ath12k-reference\wmi.h', 'build\ath12k-reference\hal.h', 'build\ath12k-reference\wifi7_hal_rx_desc.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    $aliases = @{ ath12k = @{ 'wmi_mac_addr' = 'ath12k_wmi_mac_addr_params' } }
    # bank register of the STA vdev as built by qwz_dp_tx_get_vdev_bank_config, and the same with CCMP in ENCRYPT_TYPE
    $bank = '(HAL_TCL_ENCAP_TYPE_NATIVE_WIFI * 2) & HAL_TX_BANK_CONFIG_ENCAP_TYPE | HAL_TX_BANK_CONFIG_INDEX_LOOKUP_EN | HAL_TX_BANK_CONFIG_ADDRY_EN | HAL_TX_BANK_CONFIG_VDEV_ID_CHECK_EN'
    $exprs = [ordered]@{ 'bank native wifi, STA' = $bank
        'bank + CCMP_128' = "$bank | HAL_ENCRYPT_TYPE_CCMP_128 * (HAL_TX_BANK_CONFIG_ENCRYPT_TYPE & (0ull - HAL_TX_BANK_CONFIG_ENCRYPT_TYPE))" }
    $structs = 'wmi_vdev_install_key_cmd', 'wmi_vdev_install_key_compl_event'
    $fields = @{}
    $macros = 'WMI_VDEV_INSTALL_KEY_CMDID', 'WMI_VDEV_INSTALL_KEY_COMPLETE_EVENTID', 'WMI_TAG_VDEV_INSTALL_KEY_CMD',
        'WMI_TAG_VDEV_INSTALL_KEY_COMPLETE_EVENT', 'WMI_TAG_ARRAY_BYTE', 'WMI_CIPHER_AES_CCM', 'WMI_CIPHER_NONE',
        'WMI_KEY_PAIRWISE', 'WMI_KEY_GROUP', 'WMI_PEER_SET_PARAM_CMDID', 'WMI_PEER_AUTHORIZE', 'WMI_PEER_AUTH',
        'WMI_PEER_NEED_PTK_4_WAY', 'WMI_PEER_NEED_GTK_2_WAY', 'WMI_PEER_PMF', 'WMI_VDEV_PARAM_DEF_KEYID',
        'WMI_MAX_KEY_INDEX', 'HAL_ENCRYPT_TYPE_WEP_40', 'HAL_ENCRYPT_TYPE_CCMP_128', 'HAL_ENCRYPT_TYPE_OPEN',
        'HAL_TX_BANK_CONFIG_ENCRYPT_TYPE', 'RX_MSDU_END_INFO14_DECRYPT_STATUS_CODE', 'RX_DESC_DECRYPT_STATUS_CODE_OK',
        'RX_DESC_DECRYPT_STATUS_CODE_UNPROTECTED_FRAME', 'RX_DESC_DECRYPT_STATUS_CODE_DATA_ERR',
        'RX_DESC_DECRYPT_STATUS_CODE_KEY_INVALID', 'RX_DESC_DECRYPT_STATUS_CODE_PEER_ENTRY_INVALID',
        'RX_DESC_DECRYPT_STATUS_CODE_OTHER'
}
if ($Set -eq 'm7') {
    # M7-3: disconnect (deauth via MGMT_TX, PEER_DELETE -> HTT PEER_UNMAP -> PEER_DELETE_RESP, VDEV_DOWN, VDEV_STOP ->
    # VDEV_STOPPED) and the passive mpdu_start window around frame_ctrl / qos_ctrl.
    $sides.ath12k = @('build\ath12k-reference\wmi.h', 'build\ath12k-reference\dp_htt.h', 'build\ath12k-reference\hal.h',
                      'build\ath12k-reference\wifi7_hal_rx_desc.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    $aliases = @{ ath12k = @{ 'wmi_mac_addr' = 'ath12k_wmi_mac_addr_params' } }
    $structs = 'wmi_peer_delete_cmd', 'wmi_vdev_down_cmd', 'wmi_vdev_stop_cmd', 'wmi_vdev_stopped_event',
               'wmi_peer_delete_resp_event', 'htt_t2h_peer_unmap_event', 'rx_mpdu_start_qcn9274'
    $fields = @{ rx_mpdu_start_qcn9274 = @('info2', 'info4', 'info5', 'info6', 'frame_ctrl', 'duration', 'seq_ctrl', 'addr4', 'qos_ctrl', 'ht_ctrl') }
    $macros = 'WMI_PEER_DELETE_CMDID', 'WMI_VDEV_DOWN_CMDID', 'WMI_VDEV_STOP_CMDID', 'WMI_VDEV_STOPPED_EVENTID',
        'WMI_PEER_DELETE_RESP_EVENTID', 'WMI_MGMT_TX_SEND_CMDID', 'WMI_MGMT_TX_COMPLETION_EVENTID',
        'WMI_TAG_PEER_DELETE_CMD', 'WMI_TAG_VDEV_DOWN_CMD', 'WMI_TAG_VDEV_STOP_CMD', 'WMI_TAG_VDEV_STOPPED_EVENT',
        'WMI_TAG_PEER_DELETE_RESP_EVENT', 'HTT_T2H_MSG_TYPE', 'HTT_T2H_MSG_TYPE_PEER_UNMAP', 'HTT_T2H_MSG_TYPE_PEER_UNMAP2',
        'HTT_T2H_PEER_UNMAP_INFO_VDEV_ID', 'HTT_T2H_PEER_UNMAP_INFO_PEER_ID', 'HTT_T2H_PEER_UNMAP_INFO1_MAC_ADDR_H16',
        'RX_MPDU_START_INFO2_TID', 'RX_MPDU_START_INFO4_MPDU_FCTRL_VALID', 'RX_MPDU_START_INFO4_MPDU_QOS_CTRL_VALID',
        'RX_MPDU_START_INFO6_NON_QOS'
}
if ($Set -eq 'm5c3') {
    $sides.ath12k = @('build\\ath12k-reference\\hal.h', 'build\\ath12k-reference\\dp.h', 'build\\ath12k-reference\\dp_rx.h',
                      'build\\ath12k-reference\\wifi7_hal_rx_desc.h', 'build\\ath12k-reference\\wifi7_hal.h', 'build\\ath12k-reference\\wifi7_hal_desc.h')
    $sides.qwz = @('build\\m2-reference\\qwzreg.h', 'build\\m2-reference\\qwzvar.h')
    $structs = @('rx_mpdu_start_qcn9274')
    $fields = @{ rx_mpdu_start_qcn9274 = @('info2', 'info4', 'info6', 'frame_ctrl', 'addr1', 'addr2', 'addr3', 'qos_ctrl') }
    $macros = 'DP_MAX_NWIFI_HDR_LEN', 'RX_MPDU_START_INFO6_NON_QOS', 'RX_MPDU_START_INFO2_TID',
        'RX_MSDU_END_INFO11_DECAP_FORMAT', 'RX_MSDU_END_INFO5_L3_HDR_PADDING', 'RX_MSDU_END_INFO10_MSDU_LENGTH',
        'DP_RX_DECAP_TYPE_NATIVE_WIFI', 'ATH12K_HW_TXRX_NATIVE_WIFI', 'RX_BE_PADDING0_BYTES'
}
if ($Set -eq 'm5c2') {
    $sides.ath12k = @('build\ath12k-reference\hal.h', 'build\ath12k-reference\dp.h', 'build\ath12k-reference\dp_htt.h',
                      'build\ath12k-reference\wifi7_hal.h', 'build\ath12k-reference\wifi7_hal_desc.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h', 'build\m2-reference\qwzvar.h')
    $structs = 'hal_tcl_data_cmd', 'hal_wbm_release_ring', 'ath12k_buffer_addr'
    $fields = @{ hal_wbm_release_ring = @('buf_addr_info', 'info0', 'info1', 'info2') }
    $macros = 'HAL_TCL_SW_CONFIG_BANK_ADDR', 'HAL_TX_BANK_CONFIG_EPD', 'HAL_TX_BANK_CONFIG_ENCAP_TYPE',
        'HAL_TX_BANK_CONFIG_ENCRYPT_TYPE', 'HAL_TX_BANK_CONFIG_INDEX_LOOKUP_EN', 'HAL_TX_BANK_CONFIG_ADDRX_EN',
        'HAL_TX_BANK_CONFIG_ADDRY_EN', 'HAL_TX_BANK_CONFIG_VDEV_ID_CHECK_EN', 'HAL_TCL_ENCAP_TYPE_NATIVE_WIFI',
        'HAL_TX_ADDRX_EN', 'HAL_TX_ADDRY_EN', 'HAL_TCL_DESC_TYPE_BUFFER', 'HAL_RX_BUF_RBM_SW0_BM',
        'HAL_TCL_DATA_CMD_INFO0_DESC_TYPE', 'HAL_TCL_DATA_CMD_INFO0_BANK_ID', 'HAL_TCL_DATA_CMD_INFO1_CMD_NUM',
        'HAL_TCL_DATA_CMD_INFO2_DATA_LEN', 'HAL_TCL_DATA_CMD_INFO2_PKT_OFFSET', 'HAL_TCL_DATA_CMD_INFO2_TO_FW',
        'HAL_TCL_DATA_CMD_INFO3_TID_OVERWRITE', 'HAL_TCL_DATA_CMD_INFO3_TID', 'HAL_TCL_DATA_CMD_INFO3_PMAC_ID',
        'HAL_TCL_DATA_CMD_INFO3_VDEV_ID', 'HAL_TCL_DATA_CMD_INFO4_SEARCH_INDEX', 'HAL_TCL_DATA_CMD_INFO4_CACHE_SET_NUM',
        'HTT_TCL_META_DATA_TYPE', 'HTT_TCL_META_DATA_VALID_HTT', 'HTT_TCL_META_DATA_VDEV_ID', 'HTT_TCL_META_DATA_PDEV_ID',
        'DP_TX_DESC_ID_MAC_ID', 'DP_TX_DESC_ID_MSDU_ID', 'DP_TX_DESC_ID_POOL_ID', 'HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE',
        'HAL_WBM_RELEASE_INFO0_TQM_RELEASE_REASON', 'HAL_WBM_RELEASE_TX_INFO0_TQM_RELEASE_REASON',
        'HAL_WBM_RELEASE_INFO1_TRANSMIT_COUNT', 'HAL_WBM_RELEASE_INFO2_ACK_FRAME_RSSI', 'HTT_TX_WBM_COMP_INFO0_STATUS',
        'HAL_WBM_REL_SRC_MODULE_TQM', 'HAL_WBM_REL_SRC_MODULE_FW', 'HAL_WBM_TQM_REL_REASON_FRAME_ACKED',
        'HAL_WBM_REL_HTT_TX_COMP_STATUS_OK', 'HAL_SRNG_RING_ID_SW2TCL1', 'HAL_SRNG_RING_ID_WBM2SW0_RELEASE',
        'HAL_TCL1_RING_HP', 'HAL_SEQ_WCSS_UMAC_TCL_REG'
}
if ($Set -eq 'm4d') {
    $sides.ath12k = @('build\ath12k-reference\wmi.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    $aliases = @{ ath12k = @{
        'wmi_mac_addr'    = 'ath12k_wmi_mac_addr_params'
        'wmi_ssid'        = 'ath12k_wmi_ssid_params'
        'wmi_mgmt_rx_hdr' = 'ath12k_wmi_mgmt_rx_params' } }
    $structs = 'wmi_start_scan_cmd', 'wmi_mac_addr', 'wmi_ssid', 'wmi_scan_event', 'wmi_mgmt_rx_hdr'
    $fields = @{ wmi_mac_addr = @('addr') }
    $macros = 'TLV_HDR_SIZE', 'WMI_TAG_START_SCAN_CMD', 'WMI_TAG_ARRAY_UINT32', 'WMI_TAG_ARRAY_FIXED_STRUCT',
        'WMI_TAG_ARRAY_BYTE', 'WMI_TAG_SCAN_EVENT', 'WMI_TAG_MGMT_RX_HDR', 'WMI_START_SCAN_CMDID',
        'WMI_SCAN_EVENTID', 'WMI_MGMT_RX_EVENTID', 'WMI_SCAN_FLAG_PASSIVE', 'WMI_SCAN_CHAN_STAT_EVENT',
        'WMI_SCAN_EVENT_STARTED', 'WMI_SCAN_EVENT_COMPLETED', 'WMI_SCAN_EVENT_BSS_CHANNEL',
        'WMI_SCAN_EVENT_FOREIGN_CHAN', 'WMI_SCAN_EVENT_DEQUEUED', 'WMI_SCAN_EVENT_START_FAILED',
        'WMI_SCAN_PRIORITY_LOW', 'WMI_IE_BITMAP_SIZE', 'ATH12K_SCAN_ID', 'ATH_MAX_ANTENNA'
}
if ($Set -eq 'm4c') {
    $sides.ath12k = @('build\ath12k-reference\wmi.h')
    $sides.qwz = @('build\m2-reference\qwzreg.h')
    # ath12k renamed these structs (*_params); layouts are compared under the qwz names.
    $aliases = @{ ath12k = @{
        'wmi_soc_mac_phy_hw_mode_caps' = 'ath12k_wmi_soc_mac_phy_hw_mode_caps_params'
        'wmi_hw_mode_capabilities'     = 'ath12k_wmi_hw_mode_cap_params'
        'wmi_mac_phy_capabilities'     = 'ath12k_wmi_mac_phy_caps_params'
        'wmi_soc_hal_reg_capabilities' = 'ath12k_wmi_soc_hal_reg_caps_params'
        'wmi_vdev_txrx_streams'        = 'ath12k_wmi_vdev_txrx_streams_params' } }
    $structs = 'wmi_service_ready_event', 'wmi_soc_mac_phy_hw_mode_caps', 'wmi_hw_mode_capabilities',
               'wmi_mac_phy_capabilities', 'wmi_soc_hal_reg_capabilities', 'wmi_vdev_create_cmd',
               'wmi_vdev_txrx_streams', 'wmi_vdev_set_param_cmd', 'wmi_sta_powersave_param_cmd',
               'wmi_pdev_set_ps_mode_cmd', 'wmi_sta_powersave_mode_cmd', 'wmi_pdev_set_param_cmd'
    $fields = @{}
    $macros = 'TLV_HDR_SIZE', 'WMI_TAG_ARRAY_STRUCT', 'WMI_TAG_SERVICE_READY_EVENT', 'WMI_TAG_SERVICE_READY_EXT_EVENT',
        'WMI_TAG_SOC_MAC_PHY_HW_MODE_CAPS', 'WMI_TAG_HW_MODE_CAPABILITIES', 'WMI_TAG_MAC_PHY_CAPABILITIES',
        'WMI_TAG_SOC_HAL_REG_CAPABILITIES', 'WMI_TAG_VDEV_CREATE_CMD', 'WMI_TAG_VDEV_TXRX_STREAMS',
        'WMI_TAG_VDEV_SET_PARAM_CMD', 'WMI_TAG_STA_POWERSAVE_PARAM_CMD', 'WMI_TAG_STA_POWERSAVE_MODE_CMD',
        'WMI_VDEV_CREATE_CMDID', 'WMI_VDEV_SET_PARAM_CMDID', 'WMI_STA_POWERSAVE_PARAM_CMDID',
        'WMI_STA_POWERSAVE_MODE_CMDID', 'WMI_PDEV_SET_PARAM_CMDID',
        'WMI_PDEV_PARAM_TX_CHAIN_MASK', 'WMI_PDEV_PARAM_RX_CHAIN_MASK', 'WMI_PDEV_PARAM_TXPOWER_LIMIT2G',
        'WMI_PDEV_PARAM_TXPOWER_LIMIT5G', 'WMI_VDEV_PARAM_TX_ENCAP_TYPE', 'WMI_VDEV_PARAM_RX_DECAP_TYPE',
        'WMI_VDEV_PARAM_NSS', 'WMI_VDEV_PARAM_RTS_THRESHOLD', 'WMI_VDEV_TYPE_STA', 'WMI_VDEV_SUBTYPE_NONE',
        'WMI_STA_PS_PARAM_RX_WAKE_POLICY', 'WMI_STA_PS_RX_WAKE_POLICY_WAKE', 'WMI_STA_PS_PARAM_TX_WAKE_THRESHOLD',
        'WMI_STA_PS_TX_WAKE_THRESHOLD_ALWAYS', 'WMI_STA_PS_PARAM_PSPOLL_COUNT', 'WMI_STA_PS_PSPOLL_COUNT_NO_MAX',
        'WMI_STA_PS_MODE_DISABLED', 'ATH12K_HW_TXRX_NATIVE_WIFI', 'WMI_TPC_CHAINMASK_CONFIG_BAND_2G',
        'WMI_TPC_CHAINMASK_CONFIG_BAND_5G', 'WMI_NUM_SUPPORTED_BAND_MAX', 'WMI_HOST_WLAN_2G_CAP',
        'WMI_HOST_WLAN_5G_CAP', 'WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP',
        'WMI_TLV_SERVICE_MBSS_PARAM_IN_VDEV_START_SUPPORT', 'WMI_HOST_HW_MODE_SINGLE', 'WMI_HOST_HW_MODE_DBS',
        'WMI_HOST_HW_MODE_DBS_OR_SBS', 'WMI_HOST_HW_MODE_MAX', 'WMI_HOST_HW_MODE_DBS_SBS_PRI',
        'WMI_HOST_HW_MODE_DBS_PRI', 'WMI_HOST_HW_MODE_DBS_OR_SBS_PRI', 'WMI_HOST_HW_MODE_SBS_PRI',
        'WMI_HOST_HW_MODE_SBS_PASSIVE_PRI', 'WMI_HOST_HW_MODE_SINGLE_PRI'
}
$prelude = @'
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef uint16_t __le16; typedef uint32_t __le32; typedef uint64_t __le64; typedef uint8_t bool; typedef int32_t a_sle32;
#define __packed
#define __aligned(x)
#define BIT(n) (1ull << (n))
#define BIT_ULL(n) (1ull << (n))
#define GENMASK(h, l) (((~0ull) >> (63 - (h))) & ~((1ull << (l)) - 1))
#define GENMASK_ULL GENMASK
#define howmany(x, y) (((x) + ((y) - 1)) / (y))
#define DP_SW2HW_MACID(x) ((x) + 1)
#define IEEE80211_ADDR_LEN 6
#define ETH_ALEN 6
#define sizeof_field(t, f) sizeof(((t *)0)->f)
#define WMI_TLV_CMD(grp_id) (((grp_id) << 12) | 0x1)
#define WMI_TLV_CMD_UNSUPPORTED 0
#define WMI_TLV_PDEV_PARAM_UNSUPPORTED 0
'@

function Get-Defs([string[]]$files) {
    $text = ($files | ForEach-Object { Get-Content $_ -Raw }) -join "`n"
    $text = [regex]::Replace($text, '/\*.*?\*/', ' ', 'Singleline')
    $text = [regex]::Replace($text, '//[^\n]*', '')
    $text = $text -replace '\\\r?\n', ' '
    $defs = @{}
    foreach ($m in [regex]::Matches($text, '(?m)^[ \t]*#define[ \t]+(\w+)(\([^)]*\))?[ \t]*([^\n]*)')) {
        $n = $m.Groups[1].Value
        if (-not $defs.ContainsKey($n)) { $defs[$n] = @{ Kind = 'define'; Text = "#define $n$($m.Groups[2].Value) $($m.Groups[3].Value.Trim())" } }
    }
    foreach ($m in [regex]::Matches($text, '(?s)\benum\s+(\w+)?\s*\{(.*?)\}\s*;')) {
        $block = $m.Value
        foreach ($e in [regex]::Matches($m.Groups[2].Value, '(?m)^\s*(\w+)\s*(=|,|$)')) {
            $n = $e.Groups[1].Value
            if (-not $defs.ContainsKey($n)) { $defs[$n] = @{ Kind = 'enum'; Text = $block; Key = "enum@$($m.Index)" } }
        }
    }
    foreach ($m in [regex]::Matches($text, '(?s)\bstruct\s+(\w+)\s*\{')) {
        $i = $m.Index + $m.Length; $depth = 1
        while ($depth -gt 0) { if ($text[$i] -eq '{') { $depth++ } elseif ($text[$i] -eq '}') { $depth-- }; $i++ }
        $j = $text.IndexOf(';', $i)
        $tail = $text.Substring($i, $j - $i)
        $n = $m.Groups[1].Value
        if (-not $defs.ContainsKey("struct $n")) {
            $defs["struct $n"] = @{ Kind = 'struct'; Packed = ($tail -match '__packed'); Text = $text.Substring($m.Index, $i - $m.Index) + ';' }
        }
    }
    return $defs
}

function Get-Fields([string]$text) {
    $body = $text.Substring($text.IndexOf('{') + 1); $body = $body.Substring(0, $body.LastIndexOf('}'))
    $names = New-Object Collections.Generic.List[string]; $depth = 0; $stmt = ''
    foreach ($ch in $body.ToCharArray()) {
        if ($ch -eq '{') { $depth++ } elseif ($ch -eq '}') { $depth-- }
        if ($ch -eq ';' -and $depth -eq 0) {
            if ($stmt -match '(\w+)\s*(\[[^\]]*\])?\s*(:\s*\d+)?\s*$' -and $stmt -notmatch ':\s*\d+\s*$') { $names.Add($Matches[1]) }
            $stmt = ''
        } else { $stmt += $ch }
    }
    return ,$names
}

function New-Program($defs, [string]$side) {
    if ($aliases[$side]) {
        foreach ($k in $aliases[$side].Keys) {
            $src = $defs["struct $($aliases[$side][$k])"]
            if ($src -and -not $defs.ContainsKey("struct $k")) {
                $defs["struct $k"] = @{ Kind = 'struct'; Packed = $src.Packed; Text = ($src.Text -replace "struct\s+$($aliases[$side][$k])\b", "struct $k") }
            }
        }
    }
    $out = New-Object Collections.Generic.List[string]; $done = @{}; $missing = New-Object Collections.Generic.List[string]
    $skip = 'BIT', 'BIT_ULL', 'GENMASK', 'GENMASK_ULL', 'howmany', 'DP_SW2HW_MACID', '__packed', '__aligned'
    function Add-Item([string]$key) {
        if ($done.ContainsKey($key) -or $skip -contains $key) { return }
        $d = $defs[$key]; if (-not $d) { return }
        $done[$key] = 1
        $body = if ($d.Kind -eq 'define') { $d.Text -replace '^#define\s+\w+(\([^)]*\))?', '' } else { $d.Text }
        foreach ($t in [regex]::Matches($body, 'struct\s+(\w+)')) { Add-Item "struct $($t.Groups[1].Value)" }
        foreach ($t in [regex]::Matches($body, '\b[A-Za-z_]\w*\b')) { if ($t.Value -cne $key) { Add-Item $t.Value } }
        $id = if ($d.Key) { $d.Key } else { $key }
        if ($done.ContainsKey("emit:$id")) { return }; $done["emit:$id"] = 1
        if ($d.Kind -eq 'struct' -and $d.Packed) { $out.Add("#pragma pack(push, 1)`n$($d.Text)`n#pragma pack(pop)") } else { $out.Add($d.Text) }
    }
    $print = New-Object Collections.Generic.List[string]
    foreach ($s in $structs) {
        if (-not $defs.ContainsKey("struct $s")) { $missing.Add("struct $s"); continue }
        Add-Item "struct $s"
        $print.Add("printf(""sizeof $s=%u\n"", (unsigned)sizeof(struct $s));")
        $list = if ($fields[$s]) { $fields[$s] } else { Get-Fields $defs["struct $s"].Text }
        foreach ($f in $list) { $print.Add("printf(""offsetof $s.$f=%u\n"", (unsigned)offsetof(struct $s, $f));") }
    }
    foreach ($m in $macros) {
        if (-not $defs.ContainsKey($m)) { $missing.Add($m); continue }
        Add-Item $m
        $print.Add("printf(""$m=0x%llX\n"", (unsigned long long)($m));")
    }
    foreach ($m in $(if ($exprs) { $exprs.Keys })) {
        $names = [regex]::Matches($exprs[$m], '\b[A-Z][A-Z_0-9]+\b') | ForEach-Object { $_.Value }
        $lost = @($names | Where-Object { -not $defs.ContainsKey($_) })
        if ($lost.Count) { $missing.Add("$m ($($lost[0]))"); continue }
        $names | ForEach-Object { Add-Item $_ }
        $print.Add("printf(""$m=0x%llX\n"", (unsigned long long)($($exprs[$m])));")
    }
    $src = $prelude + "`n" + ($out -join "`n") + "`nint main(void)`n{`n    " + ($print -join "`n    ") + "`n    return 0;`n}`n"
    return @{ Source = $src; Missing = $missing }
}

if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
New-Item -ItemType Directory $Work | Out-Null
$env:INCLUDE = "$env:INCLUDE;$env:WDKContentRoot\Include\10.0.19041.0\ucrt"
$env:LIB = "$env:LIB;$env:WDKContentRoot\Lib\10.0.19041.0\ucrt\x64;$IncludeRoot\Program Files\Windows Kits\10\Lib\10.0.19041.0\um\x64"
$result = @{}; $missingAll = @{}
foreach ($side in $sides.Keys) {
    $p = New-Program (Get-Defs $sides[$side]) $side
    $missingAll[$side] = $p.Missing
    $c = Join-Path $Work "$side.c"
    [IO.File]::WriteAllText($c, $p.Source)
    $log = & cl /nologo /W3 /wd4200 /TC "/Fe$Work\$side.exe" "/Fo$Work\$side.obj" $c 2>&1
    if ($LASTEXITCODE) { $log | Out-File "$Work\$side-build.txt"; throw "${side}: компиляция не удалась, см. $Work\$side-build.txt" }
    $vals = @{}
    foreach ($line in (& "$Work\$side.exe")) { $k, $v = $line -split '=', 2; $vals[$k] = $v }
    $result[$side] = $vals
}
$keys = @($result.qwz.Keys + $result.ath12k.Keys | Sort-Object -Unique)
$rows = New-Object Collections.Generic.List[string]
$diff = 0
$rows.Add("# Сверка раскладки qwz/ath12k, набор $Set ($Version)")
$rows.Add('')
$rows.Add('Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](ath12k-reference/SOURCE.txt)).')
$rows.Add('')
$rows.Add('| Величина | qwz | ath12k | |')
$rows.Add('|---|---|---|---|')
foreach ($k in $keys) {
    $q = $result.qwz[$k]; $a = $result.ath12k[$k]
    $mark = if ($null -eq $q -or $null -eq $a) { 'нет с одной стороны' } elseif ($q -ne $a) { $diff++; '**≠**' } else { '' }
    $rows.Add("| ``$k`` | $(if ($null -ne $q) { $q } else { '—' }) | $(if ($null -ne $a) { $a } else { '—' }) | $mark |")
}
$rows.Add('')
foreach ($side in $missingAll.Keys) { if ($missingAll[$side].Count) { $rows.Add("Не найдено в ${side}: " + (($missingAll[$side] | ForEach-Object { "``$_``" }) -join ', ')); $rows.Add('') } }
$rows.Add("Расхождений по значениям: $diff.")
$out = if ($Set -eq 'm4a') { "build\ref-layout-$Version.md" } else { "build\ref-layout-$Set-$Version.md" }
[IO.File]::WriteAllText((Join-Path (Get-Location) $out), ($rows -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))
"$out : diff=$diff, missing qwz=$($missingAll.qwz.Count) ath12k=$($missingAll.ath12k.Count)"
