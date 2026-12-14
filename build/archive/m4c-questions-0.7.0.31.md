# M4c (шаги 14–17) — что нужно до кода, 0.7.0.31

Последовательность qwz_mac_op_add_interface (qwz.c:22123–22344) для STA, vdev_id 0, pdev_id 0:
1. VDEV_CREATE (qwz_wmi_vdev_create :18313) — MAC `ic_myaddr` = `sc->mac_addr` (:21543; из WMI READY),
   type STA, subtype NONE, mbssid_flags/tx_vdev_id (:21761–21767), chains[2G/5G].tx/rx = num_tx/rx_chains (:21769–21776).
2. VDEV_SET_PARAM TX_ENCAP_TYPE = NATIVE_WIFI, RX_DECAP_TYPE = NATIVE_WIFI (:21794–21820).
3. VDEV_SET_PARAM NSS = число бит `cfg_tx_chainmask`, минимум 1 (:22239–22241).
4. STA_PS: RX_WAKE_POLICY=WAKE, TX_WAKE_THRESHOLD=ALWAYS, PSPOLL_COUNT=NO_MAX (:22273–22302).
5. PDEV_SET_PS_MODE DISABLED (:22304).
6. TXPOWER_LIMIT2G/5G = clamp(40, hw_min, hw_max) × 2, только для поддерживаемых диапазонов (:22329, :21579–21611).
7. VDEV_SET_PARAM RTS_THRESHOLD = `ic->ic_rtsthreshold` (:22334–22337).
`qwz_dp_vdev_tx_attach` (:22344) — только состояние хоста.

## Чего нет у нас (нужно решение)
1. **num_tx/rx_chains и cfg_tx_chainmask задаёт только `qwz_set_antenna`** (:21360–21392), он вызывается
   в mac_op_start (:21677) между MESH_MCAST и SCAN_CHAN_LIST и шлёт PDEV_SET_PARAM TX_CHAIN_MASK и
   RX_CHAIN_MASK = pdev.cap.tx/rx_chain_mask. В M4b он пропущен (reference-notes). Без него в VDEV_CREATE
   chains и NSS не определены. Варианты: (а) добавить set_antenna в начало M4c; (б) посчитать цепи
   из pdev.cap без отправки команд (расходится с qwz).
2. **Поля из SERVICE_READY и SERVICE_READY_EXT, которые мы сейчас не разбираем:**
   `hw_min_tx_power`, `hw_max_tx_power` (wmi_service_ready_event, qwzreg.h:2572–2573; qwz.c:9629);
   `supported_bands`, `tx/rx_chain_mask_2g/5g` (wmi_mac_phy_capabilities, qwzreg.h:2653–2670;
   qwz.c:9772–9797); бит сервиса MBSS_PARAM_IN_VDEV_START_SUPPORT (:21761). Нужен разбор со сверкой
   раскладки (ref-layout) и регресс на кадрах 0.7.0.30 (сырые SERVICE_READY/EXT есть в ETW HtcWmiFrame).
3. **RTS_THRESHOLD:** значение `ic_rtsthreshold` задаёт net80211 OpenBSD, его исходников локально нет.
   Нужно скачать OpenBSD `sys/net80211/ieee80211.c` и `ieee80211_var.h` (ISC) и взять число.
4. Ответа на VDEV_CREATE в qwz нет; ath12k не сверялся (vdev_create ждёт кредит, событий нет).

Код M4c не писался. Предложение: (1а), (2) с ref-layout и тестом на реальных кадрах, (3) — скачать.
