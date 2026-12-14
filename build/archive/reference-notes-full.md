# Эталоны для M3/M4

**База — 0.7.0.30 / oem53.inf** (M4a с буферами refill и M4b пройдены, [отчёт](mhi-0.7.0.30-m4b.md); M4a без буферов — 0.7.0.27 / oem50, [отчёт](mhi-0.7.0.27-m4a.md)). Защищены oem47, oem49, oem50, oem53.
- **Буферы refill до HTT SRING_SETUP обязательны.** Без них (0.7.0.28/29) прошивка после M4a не присылала ничего: ни кредитов WMI, ни событий. С 4095 буферами (0.7.0.30) кредиты возвращаются за ≤0,4 мс.
- Имена событий и констант — только из `tools/m4-symbols.ps1` (build/m4-symbols.md), не ручным подсчётом enum. 0x1D00A = WMI_WLAN_FREQ_AVOID_EVENTID (приходит ~1 с после LRO, 16 байт, не разбирается). План M3: [m3-plan.md](m3-plan.md). План M4: [m4-plan.md](m4-plan.md).

- M4b: без IDLE_PS_CONFIG — перенесено на M7. После каждой WMI-команды ждём возврата кредита WMI (2 кредита) с тайм-аутом; по истечении — стоп этапа с сырым ETW, без повтора.
- M4a, сверка qwz и ath12k ([отчёт](m4a-ref-check-0.7.0.27.md), [таблица](ref-layout-0.7.0.27.md)). Совпадают: структуры SRING_SETUP (52 байта) и RX_RING_SELECTION_CFG (68 байт), маски полей, id HTT 0xB/0xC, типы и номера HTT-колец. `hal_rx_desc_wcn7850` = 400 байт (смещения 0/144/272), это же `hal_desc_sz`; комментарий qwz «512» неверен. Расходятся: размер mac_buf (2048 у qwz, 4096 у ath12k), размер refill (4096 у qwz, у ath12k берётся из профиля), номер RXDMA2SW0 (0xB9 и 0xBA — внутренний слот rdp/wrp), маска PRE_FETCH (на байты не влияет).
- Решения ревьюера по M4a: размеры колец по qwz (mac_buf[0..1] 2048, refill 4096, err_dst 1024). У ath12k mac_buf 4096 — выбор хоста, не протокол. rdp/wrp не воспроизводим: у каждого LMAC-кольца свой слот hp/tp сразу за кольцом в удерживаемой DMA (<4 ГБ), как у M3b; номера qwz (0xA0/0xA1/0xA8/0xB9) — только для лога. PRE_FETCH = 0 (маска по ath12k, GENMASK 18:16), RESPONSE_REQUIRED не ставится. MSI = 0: маска host2rxdma у WCN7850 пуста (qwz.c:1517). Пороги колец как в qwz: RXDMA_BUF — таймер 500 мкс и low threshold = entries/8; RXDMA_DST — batch 1 и таймер 256 мкс.
- HTT T2H 0x30 (`PRIMARY_LINK_PEER_MIGRATE_IND`, 20 байт, приходит сразу после HTT version): qwz.c:13216 — `break` без действий (только MLO), в ath12k типа нет, `default`. Ответа и смены состояния нет. Поля тела не описаны ни в одном эталоне, известен только тип (биты 7:0). [Раскладка](t2h-0x30-0.7.0.27.md) Решение ревьюера: 0x30 игнорировать, как qwz, сырые байты — в `HttT2hRaw`.
- M4b (0.7.0.28), сверка скриптом `tools/ref-layout.ps1 -Set m4b` ([таблица](ref-layout-m4b-0.7.0.28.md)): структуры PDEV_SET_PARAM (16), DFS_PHYERR (8), SCAN_CHAN_LIST (16) + `wmi_channel` (28; в ath12k — `ath12k_wmi_channel_params`), LRO (80), PPDU_STATS_CFG (4), все маски и id совпадают. pdev_id везде 0 (single pdev, qwz.c:9906). PPDU_STATS шлётся дважды (num_rxmda_per_pdev 2), маска pdev 1 и 2. World-список: 2,4 ГГц активные `ALLOW_HE | 11NG_HT20`, 5 ГГц `ALLOW_HE | PASSIVE | DFS | 11NA_HT20`; `allow_he` перекрывает HT/VHT (else-if). Мощность 0/40/40, `reg_info_2` = 40<<8. Длина ARRAY_STRUCT = 28·n − 4, как в qwz.c:17043. LRO: `lro_enable` 0, сиды случайные.
- Не входит в M4b, но есть в qwz_mac_op_start между MESH_MCAST и SCAN_CHAN_LIST: `qwz_set_antenna` (qwz.c:21677) — PDEV_SET_PARAM TX_CHAIN_MASK и RX_CHAIN_MASK. В плане M4 пропущен; кандидат на M4c.
- HTC TX (qwz_htc_prepare_tx_mbuf, qwz.c:12571): для ep с контролем потока флаг NEED_CREDIT_UPDATE (0x01) и seq_no в ctrl_info — у нас так же (`WcnHtcHeaderWrite`). Кредит WMI ждём до 3 с, как qwz_wmi_cmd_send (qwz.c:16811); с 0.7.0.29.
- Буферы RXDMA ([разбор](m4a-buffers-ref-0.7.0.30.md)): оба эталона наполняют только rx_refill_buf, в dp_alloc до HTC и до SRING_SETUP (qwz.c:18978→8949, ath12k core.c:1365→dp_rx.c:1760). 4095 = 4096−1 буферов по 2048, запись buffer_addr_info: адрес | RBM SW1_BM=6 <<8 | cookie <<12, cookie = (256+n/512)<<9 | n%512. hp refill (LMAC, id 0xA0) — в памяти, в словах. ath12k для WCN7850 ещё наполняет 2 кольца MONITOR_STATUS, qwz — нет. С 0.7.0.30.

## Источники и лицензии

Основной эталон — OpenBSD qwz, локальные снимки `build/m2-reference/qwz.c` и `qwzreg.h`. Сохранять лицензионные заголовки при переносе. ath12k использовать для сверки протокола и WCN7850, исходную ревизию Linux брать из START-HERE.md. Ссылки Codebrowser ниже показывают доступную опубликованную версию, перед переносом фиксировать ревизию. GPL-код qwz-macos использовать для идей и сопоставления поведения с соблюдением ограничения владельца на копирование. [OpenBSD qwz](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c) · [OpenBSD PCI](https://github.com/openbsd/src/blob/master/sys/dev/pci/if_qwz_pci.c)

## Порядок запуска

После WLFW 0x0038 продолжить ту же AMSS-сессию. `ath12k_core_qmi_firmware_ready` и `qwz_core_qmi_firmware_ready` ведут через WLAN_INI 0x002F → WLAN_CFG 0x0023 → WLAN_MODE 0x0022 (mission). Shadow v3 вычисляется до CFG. Память HAL/CE готовится заранее, программирование CE следует после mission. WLAN_CFG содержит target CE pipe config, service-to-pipe map и shadow reg v3. Таблицы брать из профиля WCN7850, проверять направление, размер элемента и количество.

HIF выставляет CE RX → HTC READY → HTT connect → WMI connect → HTC setup complete → WMI SERVICE_READY и нужные EXT/EXT2 → обязательные REO/DP ресурсы → WMI INIT → WMI READY с MAC. qwz явно вызывает cookie conversion и настройку RX-дескрипторов перед INIT, Linux распределяет эту работу по DP/HAL. M3a заканчивается на HTC READY, M3b — на WMI READY. [ath12k core](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#868) · [ath12k QMI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#3439)

## MMIO, прерывания и DMA

WCN7850 использует динамическое окно: selector 0x310C, enable 0x40000000, банк из битов адреса 24:19, апертура 0x80000 и смещение по младшим 19 битам. Ниже 0x80000 доступ прямой. Порог 0xFE0 относится к runtime wake после инициализации. Force wake 0x3004 сверять отдельно с MHI wake doorbell. Выбор банка, read-back и доступ сериализовать. Каждое чтение 0xFFFFFFFF логировать с логическим адресом и состоянием wake, при потере обязательного регистра завершать этап.

MSI MHI — 0–2, control/data event rings — 1/2. CE — пять векторов 3–7 по конфигурации qwz, проверить фактическое выделение Windows. Опрос CE — основной путь, MSI будит обработчик. Увеличить MHI event ring 0 с 32 до 256 элементов, пересчитать арену и проверить отсутствие пересечений. Все новые DMA-диапазоны целиком ниже 4 ГиБ, с проверкой выравнивания. Публикация означает удержание до полного снятия питания. [OpenBSD PCI/MMIO](https://raw.githubusercontent.com/openbsd/src/master/sys/dev/pci/if_qwz_pci.c)

## Подтверждённые особенности M2

HOST_CAP feature_list 0x18 (TLV 0x27, LE64) входит в рабочую базу. board_info необязателен, дефолтный board_id=255. OEM regdb отправляется как bdf_type=4, ELF платы как 1, file_id=255. CAL_DONE 0x003E в успешном прогоне не наблюдался, FW ready пришёл как 0x0038. Все четыре OEM-файла и SHA-256 закреплены в [проверке пакета](package-0.7.0.22.txt). Значение 0xCAFECACE в BHI после AMSS само по себе не означает ошибку загрузки.

## Контрольные точки

ETW должен показать ACK INI/CFG/MODE, CE init, HTC READY, HTT/WMI endpoints, service bitmap и число радио, WMI INIT и WMI READY с MAC. Сохранять ограниченный hex первых HTC/WMI кадров. Проверять размеры TLV, индексы, credits, адреса и таймауты по эталону. Для M5–M6 сверить RX_BE_PADDING0_BYTES и раскладку hal_rx_desc_wcn7850 с актуальным ath12k.

## Уточнения для M3a

- По снимку qwz: WLAN_INI 0x002F — TLV 0x10 со значением 1. WLAN_MODE 0x0022 — TLV 0x01 LE32 со значением 0, TLV 0x10 со значением 0. WLAN_CFG 0x0023 — версия WIN в 0x10, целевые 9 CE в 0x11 (по 5 LE32), 14 записей service-to-pipe в 0x12 (по 3 LE32), shadow v3 в 0x17 (по LE32). Счётчики элементов массивов однобайтовые. Конечный нулевой элемент карты qwz в QMI не включается.
- CE0/3/4 TX — 16/32/2048 элементов по 16 байт. CE1/2 RX — 512/64 по 8 байт, кольца статуса того же размера по 16 байт. CE1 несёт HTC/HTT, CE2 принимает HTC/WMI, зарезервированный сервис направлен на CE2. В M3a публикуются только CE shadow v3, без DP. Индекс shadow соответствует порядку CE и типу кольца. База shadow 0x8FC, адрес назначения — HP для TX/RX и TP для статуса. Кольца и writeback указывают длины и позиции в 32-битных словах. Первичная публикация RX даёт N−2 буферов.
- PCIe-local force wake в qwz пишет 1 в 0x3004 и ждёт 5 мс. Runtime wake использует отдельный MHI doorbell по CHDBOFF + 8×127, запись старшего слова перед младшим. M3a удерживает runtime wake на время CE и снимает при успешном READY в M0. Force wake остаётся выставлен до обесточивания. Состояние Windows проверяется по MHISTATUS и по чтению обязательных MMIO. [OpenBSD PCI/MMIO](https://raw.githubusercontent.com/openbsd/src/master/sys/dev/pci/if_qwz_pci.c)
- MSI на кольцах программируется адресом и данными записи NDIS, начиная с MessageId 3. Сопоставление CE использует остаток от деления номера CE на доступное число векторов. CE4 работает без MSI. При отсутствии допустимого CE MSI используются DMA writeback и опрос.

## Уточнения для M3b

- WCN7850 подтверждён как single-pdev. Подключение идёт через HTC control endpoint 0, HTT 0x300 получает CE4/CE1, WMI control 0x100 получает CE3/CE2. Только WMI запрашивает весь исходный пул кредитов для своего endpoint. Расход считается по длине вместе с 8-байтовым HTC-заголовком, с округлением вверх. Trailer record ID 1 содержит 4-байтовые записи endpoint/credits, допустим и отдельный кадр без полезной нагрузки. CE0/3/4 TX возвращает слоты по DMA tail writeback. [OpenBSD qwz](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c) · [ath12k HTC](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/htc.c.html)
- После HTC setup complete ath12k ждёт SERVICE_READY и SERVICE_READY_EXT, а при установленном бите 220 ждёт также SERVICE_READY_EXT2. SERVICE_AVAILABLE дополняет 128 базовых битов расширенными сегментами. EXT содержит карту PHY в hardware-mode capabilities. Для WCN7850 один хостовый pdev может объединять несколько PHY. После WMI READY эталон переводит single-pdev в DBS и проверяет HTT VERSION. Ожидается major 3. [ath12k core](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#868) · [ath12k WMI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/wmi.c.html#4928)
- num_mem_reqs находится по смещению 72 в фиксированном SERVICE_READY TLV. В использованных ветках ath12k/qwz есть выходной INIT host-memory ABI, но нет выделения по входному mem_reqs. Для входного TLV использована родственная WMI TLV раскладка req_id, unit_size, num_unit_info, num_units. Для динамических единиц берётся согласованный INIT лимит vdev/peer плюс один. Размер единицы выравнивается на 4 байта. INIT отправляет 32-битные адреса chunks, все DMA-диапазоны целиком ниже 4 ГиБ. Эта ветка проверена на синтетических ненулевых запросах, фактическое число запросов OEM покажет холодный прогон. [ath10k WMI TLV](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath10k/wmi-tlv.c.html) · [ath10k подсчёт единиц](https://raw.githubusercontent.com/torvalds/linux/master/drivers/net/wireless/ath/ath10k/wmi.c)
- CMEM — первая LE64-пара адрес/размер из TARGET_CAP TLV 0x1C. В M3a OEM сообщил 0x113000 / 0x5000. M3b готовит WBM idle link list, TCL/WBM и REO SRNG, REO routing и PPT/SPT cookie conversion до WMI INIT. В диагностическом пути SPT пусты, RXDMA-буферы пользовательского трафика не выставляются. REO queue LUT у профиля qwz WCN7850 отключена. Номера колец, пороги и DMA фиксирует ETW. [OpenBSD qwz](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c) · [Параметры колец и cookie](https://raw.githubusercontent.com/openbsd/src/master/sys/dev/ic/qwzvar.h)

- WMI TLV-теги по qwz (enum посчитан скриптом, якорь 0x301 сходится): INIT 74, RESOURCE_CONFIG 75, HOST_MEMORY_CHUNK 76, SERVICE_READY_EXT 428, PDEV_SET_HW_MODE_CMD 515, PDEV_SET_HW_MODE_RESPONSE 518, HW_MODE_CAPABILITIES 529, SOC_MAC_PHY_HW_MODE_CAPS 530, SERVICE_AVAILABLE 559, SERVICE_READY_EXT2 0x334. SERVICE_AVAILABLE: TLV 559 (segment_offset + 4 слова) + ARRAY_UINT32 любой длины (берутся первые 4 слова), ошибка разбора не фатальна. Подтверждено кадром 0.7.0.25. [Разбор](m3b-0.7.0.25-analysis.md)
- Холодный прогон 0.7.0.26 (oem49, принят базой) подтвердил путь M3b: OEM шлёт mem_reqs=0; после WMI INIT, до READY, приходят 0x16005 UPDATE_FW_MEM_DUMP, 0xB00B (имени нет в qwz/ath12k), 2× 0x3A003 REG_CHAN_LIST_CC_EXT, после DBS — 0x1D021 (имени нет). HTT version 3.157. [Отчёт](mhi-0.7.0.26-m3b.md)
- ath12k wmi.h (master, 10.12.2026, build/ath12k-reference) подтверждает эти значения тегов и id 1/2/3; у общих имён enum расхождений с qwz нет.

## M4c (0.7.0.31)
- pdev caps из SERVICE_READY_EXT (qwz.c:9734-10278): первый ARRAY_STRUCT — hw modes, второй — mac_phy; выбор режима по приоритету от SINGLE; все phy выбранного режима идут в pdev 0, полосы объединяются по OR, маски берутся от последнего phy (маска 5G важнее 2G).
- Кадр 0.7.0.30: режимы 0/5/8. Режим 8 >= HW_MODE_MAX: qwz читает его приоритет за границей массива, ath12k пропускает (wmi.c:4743); мы пропускаем. Выбран режим 5 (DBS_OR_SBS), маска phy 3, полосы 3, цепи 3/3.
- Мощность из SERVICE_READY: hw_min 0, hw_max 69; TXPOWER = MIN(MAX(min,40),max)*2 = 80. Бит 253 (MBSS) установлен, поэтому mbssid_flags = 0.
- wmi_vdev_create_cmd у qwz и ath12k — 48 байт, включая vdev_stats_id_valid/id. RTS 2312 = IEEE80211_MAX_LEN (net80211, ISC, взято только число).

## M4d1 (0.7.0.32): START_SCAN / SCAN_EVENT / MGMT_RX
- START_SCAN (qwz.c:17234-17421, init 23849-23880, qwz_scan 24154-24164): wmi_start_scan_cmd 160 байт, затем ARRAY_UINT32 каналов (МГц), ARRAY_FIXED_STRUCT SSID (wmi_ssid 36), ARRAY_FIXED_STRUCT BSSID (wmi_mac_addr 8), ARRAY_BYTE IE. Без SSID qwz ставит PASSIVE; CHAN_STAT_EVENT ставится всегда. qwz/ath12k раскладки совпадают (ref-layout-m4d).
- notify_scan_events берётся из params->notify_scan_events (0x1F); биты scan_ev_* в union не заданы.
- SCAN_EVENT 0x3001 (тот же номер, что и START_SCAN_CMDID): TLV 0x24, wmi_scan_event 28 байт.
- MGMT_RX 0x7001: TLV 0x2C (wmi_mgmt_rx_hdr 68 байт, chan_freq +64, snr +4, rssi +44), кадр — первый ARRAY_BYTE, buf_len ≤ длины TLV; в STA-скане beacon приходит здесь, а не через REO.
- 0x1D00A = WLAN_FREQ_AVOID (m4-symbols), не разбирается.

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
## M5a2 (0.7.0.35): PEER_CREATE → PEER_MAP, DEFAULT_ROUTING, REO queues (qwz)
- Порядок: qwz_auth после второго recalculate_mgmt_rate вызывает qwz_mac_station_add (qwz.c:24416–24419,
  23736–23772): qwz_peer_create (22648–22692) → qwz_dp_peer_setup (23233–23268) → qwz_peer_rx_frag_setup
  (23201–23231, сообщений нет).
- PEER_CREATE (17491–17545): cmd 20 байт (vdev, MAC, type DEFAULT 0) + ARRAY_STRUCT len 8 +
  MLO_PEER_CREATE_PARAMS (0x3D5) flags 0 — обязательный хвост, иначе прошивка читает за буфером (комментарий qwz).
  Ожидание: tsleep 3 с, пока peer_id = INVALID; PEER_MAP/PEER_MAP2 принимается только для созданного MAC и
  того же vdev (13060–13096). MAP (0x3): vdev 15:8, peer 31:16 слова 0; MAC = слово 1 (LE) + младшие 16 бит
  слова 2. MAP2 (0x1E): ещё hw_peer_id 31:16 слова 2, ast_hash 15:0 слова 3.
- DEFAULT_ROUTING (param 0x13) = DP_RX_HASH_ENABLE 1 | (reo_dest << 1), reo_dest = pdev_dp.mac_id + 1;
  pdev_dp.mac_id в qwz нигде не присваивается → 0, итого 3 (mac_id из VDEV_START_RESP не используется).
- Для tid 0..16: rx_tid_setup(ba 1, ssn 0, PN none). Размер: QoS — qdesc_size(DP_BA_WIN_SZ_MAX 256) =
  128 + 3×128; tid 16 — qdesc_size(1, 16) = 128. Выравнивание HAL_LINK_DESC_ALIGN 128, память < 4 ГБ.
  qdesc_setup: заголовок owner 4 | type 8 << 4 | 0xDDBEEF << 8; rx_queue_num = tid; info0 = VLD |
  ASSOC_LNK_DESC_COUNTER 1 | AC(tid) | (ba−1) << 11 | IGNORE_AMPDU; ba 1 → 2 для QoS, RETRY только для tid 16;
  info1 = SSN 0; для QoS три ext-заголовка type 9 с 0xADBEEF/0xBDBEEF/0xCDBEEF. AC: 0,3 BE; 1,2 BK; 4,5 VI;
  остальные VO. Затем REORDER_QUEUE_SETUP (vdev, MAC, tid, адрес lo/hi, queue_no = tid, valid 1, size 1).
- Сверка ath12k ([ref-layout-m5a2](../ref-layout-m5a2-0.7.0.35.md)): DP_BA_WIN_SZ_MAX 1024 (те же 3 ext),
  rx_bitmap 9 слов вместо 8 — сдвиг полей после него; хост пишет только 0..15, они совпадают.
- Кредиты WMI: qwz ждёт кредит 3 с перед каждой командой (16811). 0x4011 = WMI_PDEV_HW_MODE_TRANSITION_EVENTID
  (скрипт m4-symbols, таблица «WMI события по id» в m4-symbols.md).

## M5b (0.7.0.36): AUTH, ASSOC, VDEV_UP (qwz + net80211)
- Порядок: AUTH (net80211, proto.c:1475) → qwz_assoc: HEMU_MODE 0, PEER_ASSOC, CONF → ASSOC_REQ (proto.c:1542, после qwz_assoc) → ответ → qwz_run: PEER_ASSOC, CONF, MIMO_PS_STATE при HT, VDEV_UP.
- Первый PEER_ASSOC идёт до ответа точки: ic_curmode = 11A (join_bss), NODE_HT ещё нет (ht_negotiate только в recv_assoc_resp, input.c:2840). Поэтому new_assoc 1, AID 0, phymode 11A, флаги AUTH|QOS, HT-скоростей нет. Второй: new_assoc 0, AID без двух старших бит, HT по IE ответа, phymode 11NA_HT40.
- PEER_ASSOC: 248 байт команды, ARRAY_BYTE скоростей, ARRAY_BYTE HT, VHT_RATE_SET (нули), пустой ARRAY_STRUCT HE и ещё три обязательных пустых (ML, EHT, ML partner).
- MGMT_TX_SEND: 36 байт + ARRAY_BYTE до 64 байт кадра (выравнивание 4), полный кадр в DMA; chanfreq 0, tx_params_valid 0.
- id: MGMT_TX_COMPLETION 0x7006, PEER_ASSOC_CONF 0x6006, SET_HEMU_MODE 0x8002 ([таблица](../ref-layout-m5b-0.7.0.36.md)).
- Состав ASSOC_REQ: net80211-ieee80211_output.c в локальных снимках нет. Поля взяты по формату 802.11 и возможностям из if_qwz_pci.c: capinfo 0x0401, listen interval 100, SSID, rates, HT cap (0x086E, A-MPDU 3, MCS 0–15), WMM info. С эталоном порядок IE не сверен.
