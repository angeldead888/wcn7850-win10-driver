# Сверка раскладки qwz/ath12k, набор m6 (0.7.0.44)

Сгенерировано `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, значения печатаются программой. qwz — `build/m2-reference/qwzreg.h`, `qwzvar.h`; ath12k — `build/ath12k-reference` ([SOURCE.txt](../ath12k-reference/SOURCE.txt)).

| Величина | qwz | ath12k | |
|---|---|---|---|
| `bank + CCMP_128` | 0x4A32 | — | нет с одной стороны |
| `bank native wifi, STA` | 0x4A02 | — | нет с одной стороны |
| `HAL_ENCRYPT_TYPE_CCMP_128` | 0x6 | 0x6 |  |
| `HAL_ENCRYPT_TYPE_OPEN` | 0x7 | 0x7 |  |
| `HAL_ENCRYPT_TYPE_WEP_40` | 0x0 | 0x0 |  |
| `HAL_TX_BANK_CONFIG_ENCRYPT_TYPE` | 0x78 | — | нет с одной стороны |
| `offsetof wmi_vdev_install_key_cmd.group_key_id` | 100 | 100 |  |
| `offsetof wmi_vdev_install_key_cmd.is_group_key_id_valid` | 96 | 96 |  |
| `offsetof wmi_vdev_install_key_cmd.key_cipher` | 24 | 24 |  |
| `offsetof wmi_vdev_install_key_cmd.key_flags` | 20 | 20 |  |
| `offsetof wmi_vdev_install_key_cmd.key_global_rsc_counter` | 36 | 36 |  |
| `offsetof wmi_vdev_install_key_cmd.key_idx` | 16 | 16 |  |
| `offsetof wmi_vdev_install_key_cmd.key_len` | 84 | 84 |  |
| `offsetof wmi_vdev_install_key_cmd.key_rsc_counter` | 28 | 28 |  |
| `offsetof wmi_vdev_install_key_cmd.key_rxmic_len` | 92 | 92 |  |
| `offsetof wmi_vdev_install_key_cmd.key_tsc_counter` | 44 | 44 |  |
| `offsetof wmi_vdev_install_key_cmd.key_txmic_len` | 88 | 88 |  |
| `offsetof wmi_vdev_install_key_cmd.peer_macaddr` | 8 | 8 |  |
| `offsetof wmi_vdev_install_key_cmd.tlv_header` | 0 | 0 |  |
| `offsetof wmi_vdev_install_key_cmd.vdev_id` | 4 | 4 |  |
| `offsetof wmi_vdev_install_key_cmd.wpi_key_rsc_counter` | 52 | 52 |  |
| `offsetof wmi_vdev_install_key_cmd.wpi_key_tsc_counter` | 68 | 68 |  |
| `offsetof wmi_vdev_install_key_compl_event.key_flags` | 16 | 16 |  |
| `offsetof wmi_vdev_install_key_compl_event.key_idx` | 12 | 12 |  |
| `offsetof wmi_vdev_install_key_compl_event.peer_macaddr` | 4 | 4 |  |
| `offsetof wmi_vdev_install_key_compl_event.status` | 20 | 20 |  |
| `offsetof wmi_vdev_install_key_compl_event.vdev_id` | 0 | 0 |  |
| `RX_DESC_DECRYPT_STATUS_CODE_DATA_ERR` | 0x2 | 0x2 |  |
| `RX_DESC_DECRYPT_STATUS_CODE_KEY_INVALID` | 0x3 | 0x3 |  |
| `RX_DESC_DECRYPT_STATUS_CODE_OK` | 0x0 | 0x0 |  |
| `RX_DESC_DECRYPT_STATUS_CODE_OTHER` | 0x5 | 0x5 |  |
| `RX_DESC_DECRYPT_STATUS_CODE_PEER_ENTRY_INVALID` | 0x4 | 0x4 |  |
| `RX_DESC_DECRYPT_STATUS_CODE_UNPROTECTED_FRAME` | 0x1 | 0x1 |  |
| `RX_MSDU_END_INFO14_DECRYPT_STATUS_CODE` | 0x1C00 | 0x1C00 |  |
| `sizeof wmi_vdev_install_key_cmd` | 104 | 104 |  |
| `sizeof wmi_vdev_install_key_compl_event` | 24 | 24 |  |
| `WMI_CIPHER_AES_CCM` | 0x4 | 0x4 |  |
| `WMI_CIPHER_NONE` | 0x0 | 0x0 |  |
| `WMI_KEY_GROUP` | 0x1 | 0x1 |  |
| `WMI_KEY_PAIRWISE` | 0x0 | 0x0 |  |
| `WMI_MAX_KEY_INDEX` | 0x3 | 0x7 | **≠** |
| `WMI_PEER_AUTH` | 0x1 | 0x1 |  |
| `WMI_PEER_AUTHORIZE` | 0x3 | 0x3 |  |
| `WMI_PEER_NEED_GTK_2_WAY` | 0x10 | 0x10 |  |
| `WMI_PEER_NEED_PTK_4_WAY` | 0x4 | 0x4 |  |
| `WMI_PEER_PMF` | 0x8000000 | 0x8000000 |  |
| `WMI_PEER_SET_PARAM_CMDID` | 0x6004 | 0x6004 |  |
| `WMI_TAG_ARRAY_BYTE` | 0x11 | 0x11 |  |
| `WMI_TAG_VDEV_INSTALL_KEY_CMD` | 0x60 | 0x60 |  |
| `WMI_TAG_VDEV_INSTALL_KEY_COMPLETE_EVENT` | 0x2A | 0x2A |  |
| `WMI_VDEV_INSTALL_KEY_CMDID` | 0x5009 | 0x5009 |  |
| `WMI_VDEV_INSTALL_KEY_COMPLETE_EVENTID` | 0x5003 | 0x5003 |  |
| `WMI_VDEV_PARAM_DEF_KEYID` | 0x21 | 0x21 |  |

Не найдено в ath12k: `HAL_TX_BANK_CONFIG_ENCRYPT_TYPE`, `bank native wifi, STA (HAL_TX_BANK_CONFIG_ENCAP_TYPE)`, `bank + CCMP_128 (HAL_TX_BANK_CONFIG_ENCAP_TYPE)`

Расхождений по значениям: 1.
