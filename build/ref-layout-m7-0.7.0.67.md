# Сверка раскладки qwz/ath12k, набор m7 (0.7.0.67)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `HTT_T2H_MSG_TYPE` | 0xFF | 0xFF |  |
| `HTT_T2H_MSG_TYPE_PEER_UNMAP` | 0x4 | 0x4 |  |
| `HTT_T2H_MSG_TYPE_PEER_UNMAP2` | 0x1F | 0x1F |  |
| `HTT_T2H_PEER_UNMAP_INFO_PEER_ID` | 0xFFFF0000 | 0xFFFF0000 |  |
| `HTT_T2H_PEER_UNMAP_INFO_VDEV_ID` | 0xFF00 | 0xFF00 |  |
| `HTT_T2H_PEER_UNMAP_INFO1_MAC_ADDR_H16` | 0xFFFF | 0xFFFF |  |
| `offsetof htt_t2h_peer_unmap_event.info` | 0 | 0 |  |
| `offsetof htt_t2h_peer_unmap_event.info1` | 8 | 8 |  |
| `offsetof htt_t2h_peer_unmap_event.mac_addr_l32` | 4 | 4 |  |
| `offsetof rx_mpdu_start_qcn9274.addr4` | 80 | 80 |  |
| `offsetof rx_mpdu_start_qcn9274.duration` | 58 | 58 |  |
| `offsetof rx_mpdu_start_qcn9274.frame_ctrl` | 56 | 56 |  |
| `offsetof rx_mpdu_start_qcn9274.ht_ctrl` | 88 | 88 |  |
| `offsetof rx_mpdu_start_qcn9274.info2` | 28 | 28 |  |
| `offsetof rx_mpdu_start_qcn9274.info4` | 44 | 44 |  |
| `offsetof rx_mpdu_start_qcn9274.info5` | 48 | 48 |  |
| `offsetof rx_mpdu_start_qcn9274.info6` | 52 | 52 |  |
| `offsetof rx_mpdu_start_qcn9274.qos_ctrl` | 86 | 86 |  |
| `offsetof rx_mpdu_start_qcn9274.seq_ctrl` | 78 | 78 |  |
| `offsetof wmi_peer_delete_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_peer_delete_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_peer_delete_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_peer_delete_resp_event.peer_macaddr` | 4 | 4 |  |
| `offsetof wmi_peer_delete_resp_event.vdev_id` | 0 | 0 |  |
| `offsetof wmi_vdev_down_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_down_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_stop_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_stop_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_stopped_event.vdev_id` | 0 | 0 |  |
| `RX_MPDU_START_INFO2_TID` | 0x78000 | 0x78000 |  |
| `RX_MPDU_START_INFO4_MPDU_FCTRL_VALID` | 0x1 | 0x1 |  |
| `RX_MPDU_START_INFO4_MPDU_QOS_CTRL_VALID` | 0x80 | 0x80 |  |
| `RX_MPDU_START_INFO6_NON_QOS` | 0x80000 | 0x80000 |  |
| `sizeof htt_t2h_peer_unmap_event` | 12 | 12 |  |
| `sizeof rx_mpdu_start_qcn9274` | 120 | 120 |  |
| `sizeof wmi_peer_delete_cmd` | 16 | 16 |  |
| `sizeof wmi_peer_delete_resp_event` | 12 | 12 |  |
| `sizeof wmi_vdev_down_cmd` | 8 | 8 |  |
| `sizeof wmi_vdev_stop_cmd` | 8 | 8 |  |
| `sizeof wmi_vdev_stopped_event` | 4 | 4 |  |
| `WMI_MGMT_TX_COMPLETION_EVENTID` | 0x7006 | 0x7006 |  |
| `WMI_MGMT_TX_SEND_CMDID` | 0x7008 | 0x7008 |  |
| `WMI_PEER_DELETE_CMDID` | 0x6002 | 0x6002 |  |
| `WMI_PEER_DELETE_RESP_EVENTID` | 0x6007 | 0x6007 |  |
| `WMI_TAG_PEER_DELETE_CMD` | 0x62 | 0x62 |  |
| `WMI_TAG_PEER_DELETE_RESP_EVENT` | 0x1C3 | 0x1C3 |  |
| `WMI_TAG_VDEV_DOWN_CMD` | 0x5E | 0x5E |  |
| `WMI_TAG_VDEV_STOP_CMD` | 0x5D | 0x5D |  |
| `WMI_TAG_VDEV_STOPPED_EVENT` | 0x29 | 0x29 |  |
| `WMI_VDEV_DOWN_CMDID` | 0x5007 | 0x5007 |  |
| `WMI_VDEV_STOP_CMDID` | 0x5006 | 0x5006 |  |
| `WMI_VDEV_STOPPED_EVENTID` | 0x5002 | 0x5002 |  |

Расхождений по значениям: 0.
