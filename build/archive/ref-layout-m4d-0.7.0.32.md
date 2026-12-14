# Сверка раскладки qwz/ath12k, набор m4d (0.7.0.32)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `ATH_MAX_ANTENNA` | 0x4 | 0x4 |  |
| `ATH12K_SCAN_ID` | 0xA000 | 0xA000 |  |
| `offsetof wmi_mac_addr.addr` | 0 | 0 |  |
| `offsetof wmi_mgmt_rx_hdr.buf_len` | 16 | 16 |  |
| `offsetof wmi_mgmt_rx_hdr.chan_freq` | 64 | 64 |  |
| `offsetof wmi_mgmt_rx_hdr.channel` | 0 | 0 |  |
| `offsetof wmi_mgmt_rx_hdr.flags` | 40 | 40 |  |
| `offsetof wmi_mgmt_rx_hdr.pdev_id` | 60 | 60 |  |
| `offsetof wmi_mgmt_rx_hdr.phy_mode` | 12 | 12 |  |
| `offsetof wmi_mgmt_rx_hdr.rate` | 8 | 8 |  |
| `offsetof wmi_mgmt_rx_hdr.rssi` | 44 | 44 |  |
| `offsetof wmi_mgmt_rx_hdr.rssi_ctl` | 24 | 24 |  |
| `offsetof wmi_mgmt_rx_hdr.rx_tsf_l32` | 52 | 52 |  |
| `offsetof wmi_mgmt_rx_hdr.rx_tsf_u32` | 56 | 56 |  |
| `offsetof wmi_mgmt_rx_hdr.snr` | 4 | 4 |  |
| `offsetof wmi_mgmt_rx_hdr.status` | 20 | 20 |  |
| `offsetof wmi_mgmt_rx_hdr.tsf_delta` | 48 | 48 |  |
| `offsetof wmi_scan_event.channel_freq` | 8 | 8 |  |
| `offsetof wmi_scan_event.event_type` | 0 | 0 |  |
| `offsetof wmi_scan_event.reason` | 4 | 4 |  |
| `offsetof wmi_scan_event.scan_id` | 16 | 16 |  |
| `offsetof wmi_scan_event.scan_req_id` | 12 | 12 |  |
| `offsetof wmi_scan_event.tsf_timestamp` | 24 | 24 |  |
| `offsetof wmi_scan_event.vdev_id` | 20 | 20 |  |
| `offsetof wmi_ssid.ssid` | 4 | 4 |  |
| `offsetof wmi_ssid.ssid_len` | 0 | 0 |  |
| `offsetof wmi_start_scan_cmd.burst_duration` | 64 | 64 |  |
| `offsetof wmi_start_scan_cmd.dwell_time_active` | 24 | 24 |  |
| `offsetof wmi_start_scan_cmd.dwell_time_active_2g` | 144 | 144 |  |
| `offsetof wmi_start_scan_cmd.dwell_time_active_6g` | 148 | 148 |  |
| `offsetof wmi_start_scan_cmd.dwell_time_passive` | 28 | 28 |  |
| `offsetof wmi_start_scan_cmd.dwell_time_passive_6g` | 152 | 152 |  |
| `offsetof wmi_start_scan_cmd.idle_time` | 48 | 48 |  |
| `offsetof wmi_start_scan_cmd.ie_bitmap` | 104 | 104 |  |
| `offsetof wmi_start_scan_cmd.ie_len` | 80 | 80 |  |
| `offsetof wmi_start_scan_cmd.mac_addr` | 88 | 88 |  |
| `offsetof wmi_start_scan_cmd.mac_mask` | 96 | 96 |  |
| `offsetof wmi_start_scan_cmd.max_rest_time` | 36 | 36 |  |
| `offsetof wmi_start_scan_cmd.max_scan_time` | 52 | 52 |  |
| `offsetof wmi_start_scan_cmd.min_rest_time` | 32 | 32 |  |
| `offsetof wmi_start_scan_cmd.n_probes` | 84 | 84 |  |
| `offsetof wmi_start_scan_cmd.notify_scan_events` | 20 | 20 |  |
| `offsetof wmi_start_scan_cmd.num_bssid` | 72 | 72 |  |
| `offsetof wmi_start_scan_cmd.num_chan` | 68 | 68 |  |
| `offsetof wmi_start_scan_cmd.num_ssids` | 76 | 76 |  |
| `offsetof wmi_start_scan_cmd.num_vendor_oui` | 136 | 136 |  |
| `offsetof wmi_start_scan_cmd.probe_delay` | 56 | 56 |  |
| `offsetof wmi_start_scan_cmd.probe_spacing_time` | 44 | 44 |  |
| `offsetof wmi_start_scan_cmd.repeat_probe_time` | 40 | 40 |  |
| `offsetof wmi_start_scan_cmd.scan_ctrl_flags` | 60 | 60 |  |
| `offsetof wmi_start_scan_cmd.scan_ctrl_flags_ext` | 140 | 140 |  |
| `offsetof wmi_start_scan_cmd.scan_id` | 4 | 4 |  |
| `offsetof wmi_start_scan_cmd.scan_priority` | 16 | 16 |  |
| `offsetof wmi_start_scan_cmd.scan_req_id` | 8 | 8 |  |
| `offsetof wmi_start_scan_cmd.scan_start_offset` | 156 | 156 |  |
| `offsetof wmi_start_scan_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_start_scan_cmd.vdev_id` | 12 | 12 |  |
| `sizeof wmi_mac_addr` | 8 | 8 |  |
| `sizeof wmi_mgmt_rx_hdr` | 68 | 68 |  |
| `sizeof wmi_scan_event` | 28 | 28 |  |
| `sizeof wmi_ssid` | 36 | 36 |  |
| `sizeof wmi_start_scan_cmd` | 160 | 160 |  |
| `TLV_HDR_SIZE` | 0x4 | 0x4 |  |
| `WMI_IE_BITMAP_SIZE` | 0x8 | 0x8 |  |
| `WMI_MGMT_RX_EVENTID` | 0x7001 | 0x7001 |  |
| `WMI_SCAN_CHAN_STAT_EVENT` | 0x10 | 0x10 |  |
| `WMI_SCAN_EVENT_BSS_CHANNEL` | 0x4 | 0x4 |  |
| `WMI_SCAN_EVENT_COMPLETED` | 0x2 | 0x2 |  |
| `WMI_SCAN_EVENT_DEQUEUED` | 0x10 | 0x10 |  |
| `WMI_SCAN_EVENT_FOREIGN_CHAN` | 0x8 | 0x8 |  |
| `WMI_SCAN_EVENT_START_FAILED` | 0x40 | 0x40 |  |
| `WMI_SCAN_EVENT_STARTED` | 0x1 | 0x1 |  |
| `WMI_SCAN_EVENTID` | 0x3001 | 0x3001 |  |
| `WMI_SCAN_FLAG_PASSIVE` | 0x1 | 0x1 |  |
| `WMI_SCAN_PRIORITY_LOW` | 0x1 | 0x1 |  |
| `WMI_START_SCAN_CMDID` | 0x3001 | 0x3001 |  |
| `WMI_TAG_ARRAY_BYTE` | 0x11 | 0x11 |  |
| `WMI_TAG_ARRAY_FIXED_STRUCT` | 0x13 | 0x13 |  |
| `WMI_TAG_ARRAY_UINT32` | 0x10 | 0x10 |  |
| `WMI_TAG_MGMT_RX_HDR` | 0x2C | 0x2C |  |
| `WMI_TAG_SCAN_EVENT` | 0x24 | 0x24 |  |
| `WMI_TAG_START_SCAN_CMD` | 0x4D | 0x4D |  |

Расхождений по значениям: 0.
