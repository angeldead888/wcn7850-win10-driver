# WMI: выбор BSS, режим канала, VDEV_START, AUTH/ASSOC, VDEV_UP (M5a, M5b)

## M5a (0.7.0.34): выбор BSS, режим канала, mgmt rate (net80211 + qwz, только логика)
- Источник: net80211-*.c/h и qwz-if_qwz_pci.c целиком (SOURCE.txt: размеры, SHA-256, id ревизий).
- Кадр (input.c:1711–1909): нужны 12 фиксированных байт; IE 1 (≤15) и SSID (≤32) обязательны.
  Канал берётся из DS (IE 3), затем из HT op (IE 61, len ≥ 22); последний IE побеждает. Канал должен
  совпасть с каналом приёма, иначе кадр отбрасывается. HT cap принимается только при len 26 (node.c:2522),
  HT op — только при len 22 (2678). SCO сбрасывается, если центр 40 МГц не по таблицам (2596–2684).
- Скорости: setup_rates = IE 1 + IE 50, не более 15. node_is_11g = 2 ГГц и есть OFDM-скорость, тогда
  NODE_ERP (node.c:2983, 3035). abg_mode: 5 ГГц → 11A; ERP → 11G (у 2G-каналов qwz есть OFDM|DYN);
  иначе 11B (node.c:3047).
- join_bss → fix_rate(SORT|NEGO|DEL) по ic_sup_rates[abg] = std rateset (if_qwz_pci.c:984–986).
  BASIC-биты берутся из setbasicrates, а не от точки доступа (ieee80211.c:1024): 11A {6,12,24},
  11B {1,2}, 11G {1,2,5.5,11}. min_basic_rate по умолчанию: 2 (2 ГГц) или 12 (ieee80211.c:1056).
  Итог: на 2 ГГц почти всегда 1 Мбит/с → CCK_LP_1M, код 0x10000103.
- Преамбула: qwz ставит IEEE80211_C_SHPREAMBLE (if_qwz_pci.c:982). reset_erp → F_SHPREAMBLE на
  этапе auth (proto.c:331–335), значит qwz для 2/5.5/11 Мбит/с взял бы короткую преамбулу (SP).
  По ответу на предложение 2 используем LP и пишем флаг в ETW. Для 1 Мбит/с разницы нет (только LP).
- Режим (qwz.c:21929–21952). supports_ht = HT cap принят и rxmcs[0] = htcap[3] ≠ 0. Если HT:
  chan40 = (htcaps & CBW20_40 0x2) и (htop0 & CHW 0x4). SCA (1) → +10, HT40; SCB (3) → −10, HT40;
  иначе HT20. Если не HT: 5 ГГц → 11A, ERP → 11G, иначе 11B. info = mode | ALLOW_HT | PASSIVE (канал ≥ 52).
- VDEV_START: requestor 0, bcn_intval = ic_lintval 100, dtim 1, flags = LDPC_RX.
  Сеть открытая → HW crypto (qwz.c:297–301), без HW_ENCRYPTION_DISABLED. pref streams = popcount
  chain mask. mbssid_flags = NON_MBSSID_AP (21740). freq2 = 0. Ответ ждём 1 с; статус ≠ 0 qwz только
  печатает и продолжает (10611–10619).
## M5b (0.7.0.36): AUTH, ASSOC, VDEV_UP (qwz + net80211)
- Порядок: AUTH (net80211, proto.c:1475) → qwz_assoc: HEMU_MODE 0, PEER_ASSOC, CONF → ASSOC_REQ (proto.c:1542, после qwz_assoc) → ответ → qwz_run: PEER_ASSOC, CONF, MIMO_PS_STATE при HT, VDEV_UP.
- Первый PEER_ASSOC идёт до ответа точки: ic_curmode = 11A (join_bss), NODE_HT ещё нет (ht_negotiate только в recv_assoc_resp, input.c:2840). Поэтому new_assoc 1, AID 0, phymode 11A, флаги AUTH|QOS, HT-скоростей нет. Второй: new_assoc 0, AID без двух старших бит, HT по IE ответа, phymode 11NA_HT40.
- PEER_ASSOC: 248 байт команды, ARRAY_BYTE скоростей, ARRAY_BYTE HT, VHT_RATE_SET (нули), пустой ARRAY_STRUCT HE и ещё три обязательных пустых (ML, EHT, ML partner).
- MGMT_TX_SEND: 36 байт + ARRAY_BYTE до 64 байт кадра (выравнивание 4), полный кадр в DMA; chanfreq 0, tx_params_valid 0.
- id: MGMT_TX_COMPLETION 0x7006, PEER_ASSOC_CONF 0x6006, SET_HEMU_MODE 0x8002 ([таблица](../archive/ref-layout-m5b-0.7.0.36.md)).
- ASSOC_REQ и AUTH сверены с ieee80211_output.c 1.149 (get_auth 1620, get_assoc_req 1748): capinfo ESS | SHSLOT = 0x0401 на 5 ГГц, listen interval 100; порядок IE: SSID, rates, ext rates (если > 8), QoS Capability 46, HT cap 45, WMM info. 46 и WMM — только при NODE_QOS (в маяке EDCA или WMM). RSN, VHT, HE нет: сеть открытая, qwz не ставит CHAN_VHT и 11AX.

## M7-3 п.0 (12.12, до кода): порядок отключения станции
**qwz (основной).** `qwz_stop` (qwz.c:401): при RUN — `qwz_run_stop` (25018), затем `qwz_deauth` (24426), затем `sc_newstate(INIT, -1)` (442).
1. `qwz_run_stop`: PEER_SET_PARAM AUTHORIZE = 0 (25028) → VDEV_DOWN (`qwz_wmi_vdev_down`, 18489; ответа не ждёт).
2. `qwz_deauth` → `qwz_mac_vdev_stop` (21863): VDEV_STOP → ждёт VDEV_STOPPED (`vdev_setup_done`, 10666) 1 с (`qwz_mac_vdev_setup_sync`, 21832); ошибка — выход без удаления peer.
3. → `qwz_mac_station_remove` (23720) → `qwz_peer_delete` (22595): PEER_DELETE → ждёт HTT PEER_UNMAP (`is_mapped = 0`, 13139) 3 с → PEER_DELETE_RESP (`delete_done`, 10533) 3 с → освобождение очередей REO (`qwz_peer_rx_tid_cleanup`, 23011).
4. Кадра deauth нет: `newstate(INIT, -1)` → `mgt == -1` → `justcleanup` (net80211 proto.c:1358, метка 1384). Deauth AUTH_LEAVE net80211 ставит в очередь только при обычном переходе (proto.c:1364), и тогда — уже после шагов 1–3 (sc_newstate в конце `qwz_newstate_task`, 1027).
5. VDEV_DELETE в qwz не реализован (`qwz_mac_vdev_delete`: «not implemented», 21826); vdev живёт до detach. Ожидания flush TX перед VDEV_DOWN/STOP в qwz нет. MGMT_TX_COMPLETION (`qwz_mgmt_tx_compl_event`, 12046) при остановке не ждут.

**ath12k (сверка, v6.12, raw GitHub; mac.c/mlme.c прочитаны частично).** Проверено по тексту: `ath12k_peer_delete` — PEER_DELETE, ожидание unmap 3 с и PEER_DELETE_RESP 3 с (peer.c); `ath12k_mac_vdev_stop` — VDEV_STOP + ожидание `vdev_setup_done` (`ATH12K_VDEV_SETUP_TIMEOUT_HZ`, значение не найдено), VDEV_DOWN не шлёт; `ATH12K_FLUSH_TIMEOUT` = `ATH12K_VDEV_DELETE_TIMEOUT_HZ` = 5 с (core.h). Не проверено по тексту (только пересказ): mac80211 `ieee80211_set_disassoc` — deauth TX, flush/ожидание статуса TX, удаление станции (peer delete), bss_info assoc = 0 (VDEV_DOWN), освобождение канала (VDEV_STOP); VDEV_DELETE — remove_interface.

**Расхождение с заданием M7-3** (deauth → MGMT_TX_COMPLETION → PEER_DELETE → RESP → VDEV_STOP → STOPPED → VDEV_DOWN → VDEV_DELETE):
- qwz: deauthorize и VDEV_DOWN первыми, VDEV_STOP до PEER_DELETE, deauth-кадра нет, VDEV_DELETE нет, есть ожидание HTT PEER_UNMAP.
- ath12k (по пересказу): deauth + flush первыми, затем PEER_DELETE, VDEV_DOWN до VDEV_STOP, VDEV_DELETE последним.
- Тайм-ауты эталонов: VDEV_STOPPED 1 с (qwz), PEER_UNMAP 3 с + PEER_DELETE_RESP 3 с (оба), flush 5 с (ath12k) — больше 1 с из задания.
Работа остановлена до решения ревьюера.

**Решение: M7-3 — порядок ath12k, без VDEV_DELETE (12.12, ревьюер).** Шаги: стоп данных (TCL ≤ 500 мс) → deauth reason 3 через MGMT_TX → MGMT_TX_COMPLETION ≤ 1 с → PEER_DELETE → HTT PEER_UNMAP ≤ 3 с → PEER_DELETE_RESP ≤ 3 с (очереди REO M5a2 не освобождать) → VDEV_DOWN (без ответа) → VDEV_STOP → VDEV_STOPPED ≤ 1 с. Тайм-аут — StopStepTimeout и следующий шаг, без повторов.

**Реализация 0.7.0.53.** `M7Disconnect(3)` в потоке M3bRun, конец окна 330 с (ключи + `WcnM6UpMs`), после AfterPing/GET_QUEUE_STATS/AfterCmd, до TxClose/SetLink(FALSE); из Halt не вызывается. Ожидание — опрос MHI, событий хоста и колец CE через `M3bReceive` (`M3bPollCe`), кольца REO dest в это время не разбираются. DEAUTH — слот 0 буфера mgmt (кадр AUTH), desc_id 2. PEER_UNMAP сверяем только по peer id из PEER_MAP (как qwz/ath12k), PEER_DELETE_RESP — vdev 0 + BSSID, VDEV_STOPPED — vdev 0. Коды M7Stop: 0 / статус MGMT_TX; 0x80000001 тайм-аут, …02 отказ отправки, …03 пропуск после SYS_ERR/MHI/CE, …04 ошибка TX. Константы — набор `m7` в `tools/ref-layout.ps1` → `build/ref-layout-m7-0.7.0.53.md`; тела и разбор — `src/wmi_m7.c`, тест `tests/m7.c`.
