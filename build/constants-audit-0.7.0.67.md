# Аудит протокольных констант 0.7.0.67

Тот же разбор enum/#define, что для WMI, против `build\m2-reference\qwzreg.h`. Код вне WMI не менялся.

| Группа | Наша константа | Наше | Символ qwz | qwz | Строка | Итог |
|---|---|---|---|---|---|---|
| HTC | WcnHtcHtt | 768 (0x300) | ATH12K_HTC_SVC_ID_HTT_DATA_MSG | 768 (0x300) | 10829 | совпадает |
| HTC | WcnHtcWmi | 256 (0x100) | ATH12K_HTC_SVC_ID_WMI_CONTROL | 256 (0x100) | 10817 | совпадает |
| HTC | WcnHtcEndpoints | 9 (0x9) | ATH12K_HTC_EP_COUNT | 9 (0x9) | 10850 | совпадает |
| HTC | literal 1 (ce_m3a.c WcnDecodeHtcReady, msg id) | 1 (0x1) | ATH12K_HTC_MSG_READY_ID | 1 (0x1) | 10687 | совпадает |
| HTC | literal 2 (wmi_m3b.c WcnHtcConnectBody) | 2 (0x2) | ATH12K_HTC_MSG_CONNECT_SERVICE_ID | 2 (0x2) | 10688 | совпадает |
| HTC | literal 3 (wmi_m3b.c WcnHtcConnect) | 3 (0x3) | ATH12K_HTC_MSG_CONNECT_SERVICE_RESP_ID | 3 (0x3) | 10689 | совпадает |
| HTC | literal 5 (wdi_miniport.c HtcSetup) | 5 (0x5) | ATH12K_HTC_MSG_SETUP_COMPLETE_EX_ID | 5 (0x5) | 10691 | совпадает |
| HTC | literal 2 (wmi_m3b.c HTC trailer flag) | 2 (0x2) | ATH12K_HTC_FLAG_TRAILER_PRESENT | 2 (0x2) | 10676 | совпадает |
| HTC | literal 1 (wmi_m3b.c credit report record id) | 1 (0x1) | ATH12K_HTC_RECORD_CREDITS | 1 (0x1) | 10758 | совпадает |
| HTT | literal 0 (wmi_m3b.c WcnHttVersion, T2H type) | 0 (0x0) | HTT_T2H_MSG_TYPE_VERSION_CONF | 0 (0x0) | 13293 | совпадает |
| HTT | literal 0 (wdi_miniport.c HttSendVersion, H2T type) | 0 (0x0) | HTT_H2T_MSG_TYPE_VERSION_REQ | 0 (0x0) | 12546 | совпадает |
| HTT | literal 3 (wmi_m3b.c WcnHttVersion, major) | 3 (0x3) | HTT_TARGET_VERSION_MAJOR | 3 (0x3) | 13307 | совпадает |
| QMI | WlfwRegister | 32 (0x20) | QMI_WLANFW_IND_REGISTER_REQ_V01 | 32 (0x20) | 6640 | совпадает |
| QMI | WlfwFwReady | 33 (0x21) | QMI_WLFW_FW_READY_IND_V01 | 56 (0x38) | 6801 | **расходится** |
| QMI | WlfwTargetCap | 36 (0x24) | QMI_WLANFW_CAP_REQ_V01 | 36 (0x24) | 6878 | совпадает |
| QMI | WlfwBdf | 37 (0x25) | QMI_WLANFW_BDF_DOWNLOAD_REQ_V01 | 37 (0x25) | 6996 | совпадает |
| QMI | WlfwHostCap | 52 (0x34) | QMI_WLANFW_HOST_CAP_REQ_V01 | 52 (0x34) | 6679 | совпадает |
| QMI | WlfwRequestMemory | 53 (0x35) | QMI_WLANFW_REQUEST_MEM_IND_V01 | 53 (0x35) | 6810 | совпадает |
| QMI | WlfwRespondMemory | 54 (0x36) | QMI_WLANFW_RESPOND_MEM_REQ_V01 | 54 (0x36) | 6811 | совпадает |
| QMI | WlfwMemoryReady | 55 (0x37) | QMI_WLFW_FW_MEM_READY_IND_V01 | 55 (0x37) | 6800 | совпадает |
| QMI | WlfwFwInitDone | 56 (0x38) | QMI_WLFW_FW_INIT_DONE_IND_V01 | не найден | — | проверить вручную |
| QMI | WlfwM3 | 60 (0x3C) | QMI_WLANFW_M3_INFO_REQ_V01 | 60 (0x3C) | 7024 | совпадает |
| QMI | WlfwWlanMode | 34 (0x22) | QMI_WLANFW_WLAN_MODE_REQ_V01 | 34 (0x22) | 7040 | совпадает |
| QMI | WlfwModeNormal | 0 (0x0) | ATH12K_FIRMWARE_MODE_NORMAL | 0 (0x0) | 59 | совпадает |
| QMI | WlfwModeOff | 4 (0x4) | ATH12K_FIRMWARE_MODE_OFF | 4 (0x4) | 6804 | совпадает |
| QMI | WlfwWlanCfg | 35 (0x23) | QMI_WLANFW_WLAN_CFG_REQ_V01 | 35 (0x23) | 7042 | совпадает |
| QMI | WlfwWlanIni | 47 (0x2F) | QMI_WLANFW_WLAN_INI_REQ_V01 | 47 (0x2F) | 7044 | совпадает |
| QMI | WlfwMaxSegments | 52 (0x34) | ATH12K_QMI_WLANFW_MAX_NUM_MEM_SEG_V01 | 52 (0x34) | 6791 | совпадает |
| QMI | WlfwBdfChunk | 6144 (0x1800) | QMI_WLANFW_MAX_DATA_SIZE_V01 | 6144 (0x1800) | 6803 | совпадает |
| QMI | WlfwRegDb | 4 (0x4) | ATH12K_QMI_BDF_TYPE_REGDB | 4 (0x4) | 7107 | совпадает |
| QMI | WlfwBoardFile | 1 (0x1) | ATH12K_QMI_BDF_TYPE_ELF | 1 (0x1) | 7106 | совпадает |
| QMI | WcnWlfwService | 69 (0x45) | ATH12K_QMI_WLFW_SERVICE_ID_V01 | 69 (0x45) | 6783 | совпадает |
| QMI | WcnPhyCapability | 87 (0x57) | QMI_WLANFW_PHY_CAP_REQ_V01 | 87 (0x57) | 6622 | совпадает |
| QRTR | WcnQrtrData | 1 (0x1) | QRTR_TYPE_DATA | 1 (0x1) | 6537 | совпадает |
| QRTR | WcnQrtrHello | 2 (0x2) | QRTR_TYPE_HELLO | 2 (0x2) | 6538 | совпадает |
| QRTR | WcnQrtrBye | 3 (0x3) | QRTR_TYPE_BYE | 3 (0x3) | 6539 | совпадает |
| QRTR | WcnQrtrNewServer | 4 (0x4) | QRTR_TYPE_NEW_SERVER | 4 (0x4) | 6540 | совпадает |
| QRTR | WcnQrtrResume | 7 (0x7) | QRTR_TYPE_RESUME_TX | 7 (0x7) | 6543 | совпадает |
| CE | WcnCeShadowBase | 2300 (0x8FC) | HAL_SHADOW_BASE_ADDR | 2300 (0x8FC) | 7130 | совпадает |
| CE | WcnCeWindow | 524288 (0x80000) | — | — | — | эталона нет локально |
| CE | WcnCeWindowSelect | 12556 (0x310C) | — | — | — | эталона нет локально |
| CE | WcnCeWakeThreshold | 4064 (0xFE0) | — | — | — | эталона нет локально |
| CE | literal 0x3004 (wdi_miniport.c ForceWake) | 12292 (0x3004) | — | — | — | эталона нет локально |
| MHI | WcnR1MhiCtrl | 56 (0x38) | MHI_CTRL | 56 (0x38) | qwz-if_qwz_pci.c:2170 | совпадает |
| MHI | WcnR1MhiStatus | 72 (0x48) | MHI_STATUS | 72 (0x48) | qwz-if_qwz_pci.c:2175 | совпадает |
| MHI | WcnR1MhiSysErr | 4 (0x4) | MHI_STATUS_SYSERR_MASK | 4 (0x4) | qwz-if_qwz_pci.c:2188 | совпадает |
| MHI | WcnR2StateMask | 65280 (0xFF00) | MHI_CTRL_MHISTATE_MASK | 65280 (0xFF00) | qwz-if_qwz_pci.c:2173 | совпадает |
| MHI | WcnR2StateShift | 8 (0x8) | MHI_CTRL_MHISTATE_SHFT | 8 (0x8) | qwz-if_qwz_pci.c:2174 | совпадает |
| MHI | WcnR2StateMask | 65280 (0xFF00) | MHI_STATUS_MHISTATE_MASK | 65280 (0xFF00) | qwz-if_qwz_pci.c:2176 | совпадает |
| MHI | WcnR2StateShift | 8 (0x8) | MHI_STATUS_MHISTATE_SHFT | 8 (0x8) | qwz-if_qwz_pci.c:2177 | совпадает |
| MHI | WcnR2StateM0 | 2 (0x2) | MHI_STATE_M0 | 2 (0x2) | qwz-if_qwz_pci.c:2180 | совпадает |
| MHI | WcnR2StateM3 | 5 (0x5) | MHI_STATE_M3 | 5 (0x5) | qwz-if_qwz_pci.c:2183 | совпадает |
| MHI | WcnR3MhiReset | 2 (0x2) | MHI_CTRL_RESET_MASK | 2 (0x2) | qwz-if_qwz_pci.c:2172 | совпадает |
| MHI | literal 0x28 (boot_mmio_windows.c WcnBindBootMmio, BHI base) | 40 (0x28) | MHI_BHI_OFFSET | 40 (0x28) | qwz-if_qwz_pci.c:2153 | совпадает |
| MHI | WcnBhiIntVec | 32 (0x20) | MHI_BHI_INTVEC | 32 (0x20) | qwz-if_qwz_pci.c:2158 | совпадает |
| MHI | WcnBhiExecEnv | 40 (0x28) | MHI_BHI_EXECENV | 40 (0x28) | qwz-if_qwz_pci.c:2159 | совпадает |
| MHI | WcnR4BhieOffset | 44 (0x2C) | MHI_BHIE_OFFSET | 44 (0x2C) | qwz-if_qwz_pci.c:2162 | совпадает |
| MHI | WcnR4BhieBase | 548 (0x224) | — | — | — | эталона нет локально |
| MHI | literal 0x360 = WcnR4BhieBase(0x324 qwz) + WcnR4TxVecDb | 864 (0x360) | PCIE_TXVECDB | 864 (0x360) | qwz-if_qwz_pci.c:180 | совпадает |
| MHI | literal 0x368 = 0x324 + WcnR4TxVecStatus | 872 (0x368) | PCIE_TXVECSTATUS | 872 (0x368) | qwz-if_qwz_pci.c:181 | совпадает |
| MHI | literal 0x394 = 0x324 + WcnR4RxVecDb | 916 (0x394) | PCIE_RXVECDB | 916 (0x394) | qwz-if_qwz_pci.c:182 | совпадает |
| MHI | literal 0x39C = 0x324 + WcnR4RxVecStatus | 924 (0x39C) | PCIE_RXVECSTATUS | 924 (0x39C) | qwz-if_qwz_pci.c:183 | совпадает |
| WLAON | WcnR4Cookie | 33031424 (0x1F80500) | PCIE_Q6_COOKIE_ADDR | 33031424 (0x1F80500) | qwz-if_qwz_pci.c:137 | совпадает |
| WLAON | WcnR4WarmSwEntry | 33031428 (0x1F80504) | WLAON_WARM_SW_ENTRY | 33031428 (0x1F80504) | qwz-if_qwz_pci.c:134 | совпадает |
| WLAON | WcnR4SocReset | 12296 (0x3008) | PCIE_SOC_GLOBAL_RESET | 12296 (0x3008) | qwz-if_qwz_pci.c:131 | совпадает |
| WLAON | WcnR4SocResetV | 1 (0x1) | PCIE_SOC_GLOBAL_RESET_V | 1 (0x1) | qwz-if_qwz_pci.c:132 | совпадает |
| WLAON | literal 0x40000000 (WcnR4WindowSelect enable bit) | 1073741824 (0x40000000) | ATH12K_PCI_WINDOW_ENABLE_BIT | 1073741824 (0x40000000) | qwz-if_qwz_pci.c:114 | совпадает |

## Расхождения

- WlfwFwReady = 33 (0x21), QMI_WLFW_FW_READY_IND_V01 = 56 (0x38), qwzreg.h:6801
- WlfwFwInitDone: символ QMI_WLFW_FW_INIT_DONE_IND_V01 не найден
