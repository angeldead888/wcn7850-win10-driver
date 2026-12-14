# Константы WMI 0.7.0.58

Сгенерировано `tools/wcn-constants.ps1` из `build\m2-reference\qwzreg.h`, сверено с `build\ath12k-reference\wmi.h` (все значения совпали). Самопроверка enum: `WMI_TAG_NDP_EVENT` = 0x300 перед явным 0x301.

| Константа | Значение | Символ | qwzreg.h | ath12k wmi.h |
|---|---|---|---|---|
| WcnWmiTagArrayU32 | 16 (0x10) | WMI_TAG_ARRAY_UINT32 | 1198 | 1248 |
| WcnWmiTagArrayStruct | 18 (0x12) | WMI_TAG_ARRAY_STRUCT | 1200 | 1250 |
| WcnWmiTagServiceReady | 32 (0x20) | WMI_TAG_SERVICE_READY_EVENT | 1203 | 1254 |
| WcnWmiTagHostMemReq | 34 (0x22) | WMI_TAG_WLAN_HOST_MEM_REQ | 1205 | 1256 |
| WcnWmiTagReady | 35 (0x23) | WMI_TAG_READY_EVENT | 1206 | 1257 |
| WcnWmiTagInit | 74 (0x4A) | WMI_TAG_INIT_CMD | 1249 | 1300 |
| WcnWmiTagResource | 75 (0x4B) | WMI_TAG_RESOURCE_CONFIG | 1250 | 1301 |
| WcnWmiTagHostMemChunk | 76 (0x4C) | WMI_TAG_WLAN_HOST_MEMORY_CHUNK | 1251 | 1302 |
| WcnWmiTagServiceExt | 428 (0x1AC) | WMI_TAG_SERVICE_READY_EXT_EVENT | 1603 | 1654 |
| WcnWmiTagHwModeCommand | 515 (0x203) | WMI_TAG_PDEV_SET_HW_MODE_CMD | 1690 | 1741 |
| WcnWmiTagHwModeResponse | 518 (0x206) | WMI_TAG_PDEV_SET_HW_MODE_RESPONSE_EVENT | 1693 | 1744 |
| WcnWmiTagHwMode | 529 (0x211) | WMI_TAG_HW_MODE_CAPABILITIES | 1704 | 1755 |
| WcnWmiTagSocHwMode | 530 (0x212) | WMI_TAG_SOC_MAC_PHY_HW_MODE_CAPS | 1705 | 1756 |
| WcnWmiTagServiceAvailable | 559 (0x22F) | WMI_TAG_SERVICE_AVAILABLE_EVENT | 1734 | 1785 |
| WcnWmiTagServiceExt2 | 820 (0x334) | WMI_TAG_SERVICE_READY_EXT2_EVENT | 1961 | 1998 |
| WcnWmiServiceReady | 1 (0x1) | WMI_SERVICE_READY_EVENTID | 688 | 720 |
| WcnWmiReady | 2 (0x2) | WMI_READY_EVENTID | 689 | 721 |
| WcnWmiAvailable | 3 (0x3) | WMI_SERVICE_AVAILABLE_EVENTID | 690 | 722 |
| WcnWmiServiceExt | 16393 (0x4009) | WMI_SERVICE_READY_EXT_EVENTID | 700 | 732 |
| WcnWmiServiceExt2 | 16418 (0x4022) | WMI_SERVICE_READY_EXT2_EVENTID | 725 | 757 |
| WcnWmiHwModeResponse | 16400 (0x4010) | WMI_PDEV_SET_HW_MODE_RESP_EVENTID | 707 | 739 |
| WcnWmiCmdInit | 1 (0x1) | WMI_INIT_CMDID | 300 | 315 |
| WcnWmiCmdSetHwMode | 16414 (0x401E) | WMI_PDEV_SET_HW_MODE_CMDID | 337 | 352 |
| WcnWmiTagPdevSetParam | 82 (0x52) | WMI_TAG_PDEV_SET_PARAM_CMD | 1257 | 1308 |
| WcnWmiTagDfsPhyerrOffload | 592 (0x250) | WMI_TAG_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMD | 1767 | 1818 |
| WcnWmiTagScanChanList | 79 (0x4F) | WMI_TAG_SCAN_CHAN_LIST_CMD | 1254 | 1305 |
| WcnWmiTagChannel | 80 (0x50) | WMI_TAG_CHANNEL | 1255 | 1306 |
| WcnWmiTagLroInfo | 426 (0x1AA) | WMI_TAG_LRO_INFO_CMD | 1601 | 1652 |
| WcnWmiCmdPdevSetParam | 16387 (0x4003) | WMI_PDEV_SET_PARAM_CMDID | 310 | 325 |
| WcnWmiCmdDfsPhyerrOffload | 40965 (0xA005) | WMI_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMDID | 453 | 478 |
| WcnWmiCmdScanChanList | 12291 (0x3003) | WMI_SCAN_CHAN_LIST_CMDID | 303 | 318 |
| WcnWmiCmdLroConfig | 118800 (0x1D010) | WMI_LRO_CONFIG_CMDID | 570 | 598 |
| WcnWmiPdevParamPmfQos | 34 (0x22) | WMI_PDEV_PARAM_PMF_QOS | 935 | 976 |
| WcnWmiPdevParamDynamicBw | 10 (0xA) | WMI_PDEV_PARAM_DYNAMIC_BW | 911 | 952 |
| WcnWmiPdevParamArpAcOverride | 35 (0x23) | WMI_PDEV_PARAM_ARP_AC_OVERRIDE | 936 | 977 |
| WcnWmiPdevParamMeshMcast | 143 (0x8F) | WMI_PDEV_PARAM_MESH_MCAST_ENABLE | 1044 | 1085 |
| WcnWmiServiceExt2Bit | 220 (0xDC) | WMI_TLV_SERVICE_EXT2_MSG | 2183 | 2262 |
| WcnWmiServiceRegCcExt | 281 (0x119) | WMI_TLV_SERVICE_REG_CC_EXT_EVENT_SUPPORT | 2192 | 2272 |
| WcnWmiServicePeerMetadataV1 | 365 (0x16D) | WMI_TLV_SERVICE_PEER_METADATA_V1A_V1B_SUPPORT | 2196 | 2280 |
| WcnWmiMemMax | 32 (0x20) | WMI_MAX_MEM_REQS | 127 | 84 |
| WcnWmiServiceSegmentWords | 4 (0x4) | WMI_SERVICE_SEGMENT_BM_SIZE32 | 2597 | 2691 |
| WcnWmiTagMacPhyCaps | 528 (0x210) | WMI_TAG_MAC_PHY_CAPABILITIES | 1703 | 1754 |
| WcnWmiTagSocHalRegCaps | 532 (0x214) | WMI_TAG_SOC_HAL_REG_CAPABILITIES | 1707 | 1758 |
| WcnWmiHwModeSingle | 0 (0x0) | WMI_HOST_HW_MODE_SINGLE | 167 | 194 |
| WcnWmiHwModeMax | 6 (0x6) | WMI_HOST_HW_MODE_MAX | 175 | 202 |
| WcnWmiHwModeDbsSbsPri | 0 (0x0) | WMI_HOST_HW_MODE_DBS_SBS_PRI | 182 | 209 |
| WcnWmiHwModeDbsPri | 1 (0x1) | WMI_HOST_HW_MODE_DBS_PRI | 183 | 210 |
| WcnWmiHwModeDbsOrSbsPri | 2 (0x2) | WMI_HOST_HW_MODE_DBS_OR_SBS_PRI | 184 | 211 |
| WcnWmiHwModeSbsPri | 3 (0x3) | WMI_HOST_HW_MODE_SBS_PRI | 185 | 212 |
| WcnWmiHwModeSbsPassivePri | 4 (0x4) | WMI_HOST_HW_MODE_SBS_PASSIVE_PRI | 186 | 213 |
| WcnWmiHwModeSinglePri | 5 (0x5) | WMI_HOST_HW_MODE_SINGLE_PRI | 187 | 214 |
| WcnWmiHwModeMaxPri | 6 (0x6) | WMI_HOST_HW_MODE_MAX_PRI | 190 | 217 |
| WcnWmiHwModeDbs | 1 (0x1) | WMI_HOST_HW_MODE_DBS | 168 | 195 |
| WcnWmiHwModeSbsPassive | 2 (0x2) | WMI_HOST_HW_MODE_SBS_PASSIVE | 169 | 196 |
| WcnWmiHwModeSbs | 3 (0x3) | WMI_HOST_HW_MODE_SBS | 170 | 197 |
| WcnWmiHwModeDbsSbs | 4 (0x4) | WMI_HOST_HW_MODE_DBS_SBS | 171 | 198 |
| WcnWmiHwModeDbsOrSbs | 5 (0x5) | WMI_HOST_HW_MODE_DBS_OR_SBS | 172 | 199 |
| WcnWmiMaxRadios | 3 (0x3) | MAX_RADIOS | 5909 | только qwz |
| WcnWmiWlan2gCap | 1 (0x1) | WMI_HOST_WLAN_2G_CAP | 194 | только qwz |
| WcnWmiWlan5gCap | 2 (0x2) | WMI_HOST_WLAN_5G_CAP | 195 | только qwz |
| WcnWmiServiceMbssInVdevStart | 253 (0xFD) | WMI_TLV_SERVICE_MBSS_PARAM_IN_VDEV_START_SUPPORT | 2186 | 2266 |
| WcnWmiPdevParamTxChainMask | 1 (0x1) | WMI_PDEV_PARAM_TX_CHAIN_MASK | 902 | 943 |
| WcnWmiPdevParamRxChainMask | 2 (0x2) | WMI_PDEV_PARAM_RX_CHAIN_MASK | 903 | 944 |
| WcnWmiPdevParamTxPower2g | 3 (0x3) | WMI_PDEV_PARAM_TXPOWER_LIMIT2G | 904 | 945 |
| WcnWmiPdevParamTxPower5g | 4 (0x4) | WMI_PDEV_PARAM_TXPOWER_LIMIT5G | 905 | 946 |
| WcnWmiTagVdevCreate | 86 (0x56) | WMI_TAG_VDEV_CREATE_CMD | 1261 | 1312 |
| WcnWmiTagVdevTxrxStreams | 411 (0x19B) | WMI_TAG_VDEV_TXRX_STREAMS | 1586 | 1637 |
| WcnWmiTagVdevSetParam | 95 (0x5F) | WMI_TAG_VDEV_SET_PARAM_CMD | 1270 | 1321 |
| WcnWmiTagStaPsParam | 109 (0x6D) | WMI_TAG_STA_POWERSAVE_PARAM_CMD | 1284 | 1335 |
| WcnWmiTagStaPsMode | 108 (0x6C) | WMI_TAG_STA_POWERSAVE_MODE_CMD | 1283 | 1334 |
| WcnWmiCmdVdevCreate | 20481 (0x5001) | WMI_VDEV_CREATE_CMDID | 377 | 386 |
| WcnWmiCmdVdevSetParam | 20488 (0x5008) | WMI_VDEV_SET_PARAM_CMDID | 384 | 393 |
| WcnWmiCmdStaPsParam | 36866 (0x9002) | WMI_STA_POWERSAVE_PARAM_CMDID | 447 | 472 |
| WcnWmiCmdStaPsMode | 36865 (0x9001) | WMI_STA_POWERSAVE_MODE_CMDID | 446 | 471 |
| WcnWmiVdevTypeSta | 2 (0x2) | WMI_VDEV_TYPE_STA | 5168 | 4809 |
| WcnWmiVdevSubtypeNone | 0 (0x0) | WMI_VDEV_SUBTYPE_NONE | 5174 | 4815 |
| WcnWmiVdevFlagsNonMbssidAp | 1 (0x1) | WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP | 216 | только qwz |
| WcnWmiBandMax | 2 (0x2) | WMI_NUM_SUPPORTED_BAND_MAX | 2211 | 2301 |
| WcnWmiBand2g | 0 (0x0) | WMI_TPC_CHAINMASK_CONFIG_BAND_2G | 2209 | 2299 |
| WcnWmiBand5g | 1 (0x1) | WMI_TPC_CHAINMASK_CONFIG_BAND_5G | 2210 | 2300 |
| WcnWmiVdevParamTxEncap | 48 (0x30) | WMI_VDEV_PARAM_TX_ENCAP_TYPE | 1098 | 1140 |
| WcnWmiVdevParamRxDecap | 91 (0x5B) | WMI_VDEV_PARAM_RX_DECAP_TYPE | 1141 | 1183 |
| WcnWmiVdevParamNss | 34 (0x22) | WMI_VDEV_PARAM_NSS | 1084 | 1126 |
| WcnWmiVdevParamRts | 1 (0x1) | WMI_VDEV_PARAM_RTS_THRESHOLD | 1051 | 1093 |
| WcnWmiTxrxNativeWifi | 1 (0x1) | ATH12K_HW_TXRX_NATIVE_WIFI | 5422 | 5020 |
| WcnWmiStaPsRxWakePolicy | 0 (0x0) | WMI_STA_PS_PARAM_RX_WAKE_POLICY | 5184 | 4825 |
| WcnWmiStaPsRxWake | 0 (0x0) | WMI_STA_PS_RX_WAKE_POLICY_WAKE | 5413 | 5011 |
| WcnWmiStaPsTxWakeThreshold | 1 (0x1) | WMI_STA_PS_PARAM_TX_WAKE_THRESHOLD | 5185 | 4826 |
| WcnWmiStaPsTxWakeAlways | 1 (0x1) | WMI_STA_PS_TX_WAKE_THRESHOLD_ALWAYS | 5235 | 4845 |
| WcnWmiStaPsPspollCount | 2 (0x2) | WMI_STA_PS_PARAM_PSPOLL_COUNT | 5186 | 4827 |
| WcnWmiStaPsPspollNoMax | 0 (0x0) | WMI_STA_PS_PSPOLL_COUNT_NO_MAX | 5251 | 4861 |
| WcnWmiStaPsModeDisabled | 0 (0x0) | WMI_STA_PS_MODE_DISABLED | 3679 | 3717 |
