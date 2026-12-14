# WMI: START_SCAN, SCAN_EVENT, MGMT_RX (M4d)

## M4d1 (0.7.0.32): START_SCAN / SCAN_EVENT / MGMT_RX
- START_SCAN (qwz.c:17234-17421, init 23849-23880, qwz_scan 24154-24164): wmi_start_scan_cmd 160 байт, затем ARRAY_UINT32 каналов (МГц), ARRAY_FIXED_STRUCT SSID (wmi_ssid 36), ARRAY_FIXED_STRUCT BSSID (wmi_mac_addr 8), ARRAY_BYTE IE. Без SSID qwz ставит PASSIVE; CHAN_STAT_EVENT ставится всегда. qwz/ath12k раскладки совпадают (ref-layout-m4d).
- notify_scan_events берётся из params->notify_scan_events (0x1F); биты scan_ev_* в union не заданы.
- SCAN_EVENT 0x3001 (тот же номер, что и START_SCAN_CMDID): TLV 0x24, wmi_scan_event 28 байт.
- MGMT_RX 0x7001: TLV 0x2C (wmi_mgmt_rx_hdr 68 байт, chan_freq +64, snr +4, rssi +44), кадр — первый ARRAY_BYTE, buf_len ≤ длины TLV; в STA-скане beacon приходит здесь, а не через REO.
- 0x1D00A = WLAN_FREQ_AVOID (m4-symbols), не разбирается.
