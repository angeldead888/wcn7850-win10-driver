# Кольцо команд REO: REO_CMD + REO_STATUS (проект, 12.12.2026)

Задание после peers-review, п.2. Код: `src/reo_cmd.c/.h`, константы `src/reo_regs.h` (только `tools/reo-constants.ps1`), тест `tests/reo.c`. С 0.7.0.51 (M7-1) подключено только наблюдение: `WcnReoPending` в DP (пусто), зонд `ReoRingProbe` (DpInit, PeerAssoc, AfterPing, Halt), `ReoStatusRaw`; команды не шлются. С 0.7.0.52 (M7-2) — одна GET_QUEUE_STATS TID 0 без CLEAR в конце окна (между AfterPing и link down), только если AfterPing весь 0: запись 0 → номер 1, `Pending.Add`, барьер, hp 12 в 0xA3B020; опрос hp-слота статуса 10 мс × 100; свой статус → `ReoStatusRaw` + `ReoQueueStats`, `Pending.Take`, tp 28 в 0xA3B0AC; нет — `ReoNoStatus`, tp не трогаем. tp REO_STATUS = HP + (`HAL_REO1_RING_TP` − `HAL_REO1_RING_HP`) по qwz_hal_srng_setup (qwz.c:20112), обе из `reo-constants.ps1`. Эталон статуса байтами — `TestReference` в `tests/reo.c`. Наш счёт TID 0 (`M7Tid0`): QoS-данные точки, tid 0, unicast MSDU и MPDU (FIRST_MSDU_IN_MPDU записи REO).

**Статусы без команды (M7-1, по qwz_dp_process_reo_status, qwz.c:16580):** qwz читает 7 тегов (0x11D, 0x11E, 0x11F, 0x120, 0x132, 0x133, 0xAC), номер из заголовка ищет в `reo_cmd_list`; не нашёл — статус молча отбрасывается, неизвестный тег — printf и пропуск; «самостоятельных» статусов qwz не выделяет. Без пары в командах только DESCRIPTOR_THRESHOLD_REACHED (0x133, пороги link-дескрипторов REO — qwz их не настраивает), FLUSH_TIMEOUT_LIST (0x132) — ответ на команду 4, которую qwz не шлёт (ENOTSUP, qwz.c:8271); у нас ожидаем 0 статусов. Теги — `WcnReoStatusTagName` (из `reo-constants.ps1`).

## Что уже есть в драйвере (с M3b)
- Кольцо 20 REO_CMD (SW → REO): база DpReo+0x28c, head 0x3020, 256 записей × 12 слов. Кольцо 21 REO_STATUS (REO → SW): база DpReo+0xa84, head 0x30a8, 2048 × 28 слов. Совпадает с `wcn7850_regs` (qwz.c:2008, 2011) и `HAL_REO_CMD_HP` / `HAL_REO_STATUS_HP` (qwzreg.h:7509, 7534). Проверка — static assert в `tests/reo.c`.
- Номера команд 1..256 записаны в слово 2 каждой записи при подготовке DP, как `qwz_hal_reo_init_cmd_ring` (qwz.c:8008). Номер берётся из записи и сохраняется.
- Указатели: REO_CMD — hp (в словах) пишем в head (0x3020), tp карта пишет в слово после кольца. REO_STATUS — hp карта пишет в слово после кольца, tp пишем в head+4. Так же устроены TCL (источник) и REO2SW (приёмник) в M5c.
- Запись в 0x3020 и 0x30ac выше 0x80000 — через селектор окна 0x310C, как все регистры DP.

## Команды (как в qwz)
| Команда | Слова записи (LE) | Эталон |
|---|---|---|
| GET_QUEUE_STATS | tl = 0x119<<1 \| 40<<10; cmd = номер \| STATUS_REQUIRED (бит 16); queue_addr_lo; info0 = addr_hi \| CLEAR(бит 8) | qwz.c:8031-8056 |
| UPDATE_RX_QUEUE, PN вкл. | tl = 0x153<<1 \| 36<<10; info0 = UPD_PN\|PN_VALID\|SVLD\|PN_SIZE\|PN_CHECK = 0x62880000; info1 = PN_CHECK (бит 27); info2 = окно 2−1 \| PN_SIZE 48 (1<<10); pn[] = 0, SSN 0 | qwz.c:8108-8236, 23299-23361 |
| UPDATE_RX_QUEUE, окно BA | info0 = UPD_BA_WINDOW_SIZE \| UPD_SSN; info2 = окно−1 \| SSN<<13; окно 1 → 2 | qwz.c:23038-23066 |
- Статус требуем всегда: это единственный ответ REO. Отличие от qwz: запись после TLV чистим целиком (qwz — только длину команды); хвост за длиной TLV карта не читает.
- Адрес очереди: ниже 4 ГБ (CLAUDE.md 5), выравнивание 128; блок из M5a2: TID 0..15 по 512 байт, TID 16 — 128 (`WcnM5a2QdescOffset`).
- Одновременно ждём не больше 32 команд; номер, который уже ждёт, второй раз не шлём (qwz: EBUSY).

## Статусы
- Тег из tl (HAL_SRNG_TLV_HDR_TAG), заголовок: номер 15:0, время 25:16, исполнение 27:26 (0 Success, 1 Blocked, 2 Failed, 3 ResourceBlocked).
- GET_QUEUE_STATS_STATUS (0x11D, 104 байта): SSN, cur_idx, PN[4], время enqueue/dequeue, bitmap[9], счётчики mpdu/msdu/timeout/fdtb/duplicate/fio/bar, num_mpdu/msdu, total_bytes, info4, looping.
- **info4 сомнительно:** в qwz HOLE_COUNT = 27:12 перекрывает WINDOW_JMP2K = 15:12 (qwzreg.h:10179-10180). Читаем late_rx 11:0 и jmp2k 15:12, остальное — сырым info4 (CLAUDE.md 5).
- UPDATE_RX_REO_QUEUE_STATUS (0xAC): только заголовок.
- Любой другой тег, номер не из ожидающих или исполнение ≠ Success — сырые 112 байт в ETW и стоп шага.

## Порядок будущих прогонов (каждый — отдельное задание)
1. **REO-1, только GET_QUEUE_STATS для TID 0**, без CLEAR: один раз после ping, до link down. Ждём статус ≤ 1 с опросом. В ETW: запись команды (48 байт), запись статуса (112 байт), разобранные поля. Успех: Success, номер совпал, num_mpdu ≈ числу unicast TID 0 в нашей статистике. Состояние REO не меняется.
2. **REO-2, UPDATE_RX_QUEUE с PN на 17 очередей** — после события INSTALL_KEY для PTK, до AUTHORIZE (порядок qwz/Linux: ключ, затем PN). Ждём 17 статусов Success. Потом GET_QUEUE_STATS TID 0 и 16 для сверки. Хостовый счётчик unicast остаётся как сверка (кандидаты 0.7.0.49). Ошибки PN_CHECK_FAILED карта шлёт в REO2SW0 (кольцо 0) — сейчас только смотрим, разбор добавить до прогона.
3. **REO-3, согласие на ADDBA:** UPDATE {окно = min(bufsz, 64), SSN} → WMI_PEER_REORDER_QUEUE_SETUP (окно) → ADDBA Response status 0 с тем же token. До открытия порта ADDBA игнорировать. DELBA: окно 1.
- Стопы для всех: нет статуса за 1 с (ReoNoStatus), исполнение ≠ Success (ReoFailed), неизвестный тег или номер (ReoUnexpected), нет места в кольце (ReoFull).

## M7-4 п.0: PN_CHECK в очередях пира и групповые кадры (12.12)
- qwz `qwz_dp_peer_rx_pn_replay_config` (qwz.c:23299): только для парного ключа (`IEEE80211_KEY_GROUP` → return 0, 23318),
  комментарий 23314: PN групповых кадров проверяет net80211. UPDATE_RX_QUEUE: upd0 PN|PN_SIZE|PN_VALID|PN_CHECK|SVLD,
  upd1 PN_CHECK, pn_size 48 (23322–23340). Цикл **tid 0..15** (`IEEE80211_NUM_TID`), очередь 16 (non-QoS) не трогает.
  Вызов — после INSTALL_KEY парного ключа (qwz.c:862), выключение при удалении ключа (921).
- ath12k `ath12k_dp_rx_peer_pn_replay_config` (dp_rx.c:799): тоже только PAIRWISE (комментарий 814), цикл **tid 0..16**
  (`<= IEEE80211_NUM_TIDS`, 832) — с non-QoS очередью. Групповые кадры: `is_mcbc` → снимается RX_FLAG_PN_VALIDATED
  (dp_rx.c:1089), PN проверяет mac80211 (1181). qwz так же: `is_mcbc` по RX_MSDU_END_INFO13_MCAST_BCAST (qwz.c:1405, 15523).
- **Обходит ли REO проверку для групповых кадров — в эталонах не сказано.** Оба включают PN_CHECK на очередях пира, куда
  приходят и групповые кадры точки (addr2 = BSSID; у нас non-QoS → очередь 16, tid дескриптора 0). То, что ath12k включает
  очередь 16 и групповой трафик при этом работает, — косвенный довод «REO их не проверяет или проверяет иначе», не строка кода.
- **Куда REO кладёт ошибку PN — в эталонах два пути, выбор не задаётся драйвером:**
  1) REO2SW0 (`reo_except_ring`, HAL_REO_EXCEPTION, qwz.c:8365): qwz_dp_process_rx_err (14857) код ошибки не читает,
     кадры отбрасывает, link-дескриптор возвращает в WBM (PUT_IN_IDLE, 14919). ath12k (wifi7) читает info0 ERROR_CODE.
  2) WBM2SW release (`rx_rel_ring`, qwz.c:8357), rel_src REO: код из HAL_WBM_RELEASE_INFO0_REO_ERROR_CODE (14988–14992),
     `qwz_dp_rx_h_reo_err` (15012): HAL_REO_DEST_RING_ERROR_CODE_PN_CHECK_FAILED → отброс (15024).
  qwz_hal_reo_hw_setup (1195) задаёт только FRAG/BAR → REO2SW0, назначение ошибок PN не пишет.
- У нас: REO2SW0 = DpRings 13, WBM2SW3 = DpRings 4; оба только наблюдаются (tail не двигаем, буферы не возвращаются),
  этап кончается при 100 / 1000 записей (`M5cExceptMax`, `M5cWbmErrMax`). «Вернуть буфер тем же путём» = не возвращать.
- **Решение: M7-4: qwz 0..15; ath12k 0..16 — отложено (13.12, ревьюер).** UPDATE_RX_QUEUE с PN — 16 очередей TID 0..15,
  TID 16 не трогать. ReoErrRaw — из REO2SW0 и WBM2SW3 (сырые байты, кольцо, код; раскладка и коды только скриптом),
  PnCheckFailed по коду из любого кольца; буферы не возвращать, конец этапа по 100/1000 записей — стоп.

## Реализация 0.7.0.54 (M7-4)
- PN: M7ReoPnEnable сразу после подтверждения INSTALL_KEY PTK (состояние ключей → GTK), до GTK и AUTHORIZE: 16 × UPDATE_RX_QUEUE
  (TID 0..15, записи REO_CMD 0..15, номера 1..16), одна запись hp, статусы ≤ 1 с; не 16 × Success — стоп "ReoPnFailed".
  TID 16 не трогается, на смену GTK ничего. После ping — GET_QUEUE_STATS TID 0 и 16 (номера 17, 18). Общий код M7ReoBatch.
- Кольца ошибок: M7ErrRings (только чтение, буферы не возвращаются): ReoErrRaw первые 32 записи каждого кольца.
  Раскладка и коды — tools/reo-constants.ps1 (qwz, плюс WCN_ATH12K_* для сверки). Поля кода совпадают
  (REO dest INFO0 2:1 / 7:3, WBM INFO0 2:0, 25:24, 30:26; PN_CHECK_FAILED 11; qwzreg.h 8455-8457, 9595-9603;
  ath12k wifi7_hal_desc.h 724-725, 1709-1715, hal.h 402).
- **Расхождение эталонов: DA_MCBC.** qwz: rx_mpdu_desc INFO0 бит 28 (qwzreg.h:8191), rx_msdu_desc бит 26 (8277).
  ath12k: rx_msdu_desc бит 20 (wifi7_hal_desc.h:599), в rx_mpdu_desc биты 28..31 — TID (500), бит 26 msdu — INTRA_BSS.
  Читаются обе раскладки (GroupQwz, GroupAth12k), групповой = любая; запись группового кадра останавливает этап
  ("ErrGroupFrame"). Ложный стоп возможен при нечётном TID в записи ошибки (раскладка ath12k) — сырые байты в ReoErrRaw.

## M7-5 п.0 (13.12): приём ADDBA/DELBA — qwz и net80211 (строки m2-reference)
Порядок на ADDBA Request (STA = получатель):
- net80211 `ieee80211_recv_addba_req` (input.c:3023): игнор, если не RUN или RSN и порт закрыт (3033-3035) — у нас «до AUTHORIZE».
  Окно: bufsz из запроса; 0 или > 64 → 64 (3115, `IEEE80211_BA_MAX_WINSZ` 64, node.h:270).
  Ответ (params): policy — копия из запроса (3117), A-MSDU = 1 всегда (3120), bufsz = окно, TID; delayed без HTCAP_DELAYEDBA → отказ (3102).
  Затем `ic_ampdu_rx_start` (qwz → задача) и после неё `ieee80211_addba_req_accept` (3152) → ADDBA Response status 0.
- ADDBA Response (output.c:1986-2012): token, status (2), params (2), timeout (2) = эхо запроса (`ba_timeout_val / TU`, 2009).
  **SSN в ответе нет.** При отказе params = только TID, timeout 0.
- qwz `qwz_rx_agg_start` (qwz.c:24719) → `qwz_peer_rx_tid_setup` → очередь уже активна (настроена при PEER_ASSOC):
  `qwz_peer_rx_tid_reo_update` (23038: UPDATE_RX_QUEUE, upd0 = BA_WINDOW_SIZE | SSN, SSN из запроса)
  → `qwz_wmi_peer_rx_reorder_queue_setup` (23138, тот же qdesc, ba_valid 1, окно) → accept → ответ.
  Статус REO qwz **не ждёт** (`qwz_dp_tx_send_reo_cmd(..., NULL)`, 23057); порядок тот же. Окно 1 кодируется как 2-1 (8212-8219).
- Повторный ADDBA при активной сессии (3069-3078): **не отвечать**, только перезапуск таймера бездействия
  (исключение — PBAC: двигать окно). Задание п.1 требует ответить тем же окном — **расхождение**.
DELBA от точки (инициатор, `ieee80211_recv_delba` 3310): без ответа; `ic_ampdu_rx_stop` → `qwz_rx_agg_stop` (24741):
  UPDATE_RX_QUEUE окно 1 без SSN (update_ssn 0) → REORDER_QUEUE_SETUP окно 1, ba_valid 1. Совпадает с п.2.
Отключение: net80211 `ieee80211_ba_del` (node.c:2221) — только сброс состояния, **DELBA не шлёт, ampdu_rx_stop не зовёт**.
  qwz при удалении peer — `qwz_peer_rx_tid_cleanup` (22633), удаляет все TID-очереди (не только BA); M7-3 этого не делает.
Наша точка (трасса 0.7.0.54, BaAction): AddbaReq Token 1, TID 0, BufSize 64, Timeout 0, Immediate 1, A-MSDU 1, SSN 1;
  без ответа через ~1 с DELBA reason 37 (Initiator 1).

## M7-5 п.0b: qdesc
- Блок на TID 0..15 — 512 байт = hal_rx_reo_queue 128 + 3 × hal_rx_reo_queue_ext 128 (ref-layout m5a2, archive/ref-layout-m5a2-0.7.0.35.md:92-93,
  qwz = ath12k). Окно 64 требует 1 ext (`qwz_hal_reo_qdesc_size` ≤ 105 → 1, qwz.c:22729). Заголовки трёх ext с magic
  ставит `WcnM5a2QdescSetup` (wmi_m5a2.c, по qwz_hal_reo_qdesc_setup 22761) для TID 0..15 в M5a2. Хватает, правок раскладки нет.
Решения ревьюера M7-5 (13.12): 1) повтор ADDBA при активной сессии — не отвечать, перезапуск таймера, событие AddbaRepeat
  (сырые байты), AddbaRepeat — стоп; 2) окно = bufsz при 1..64, иначе 64 (input.c:3115); 3) ответ: status 0, token и TID
  из запроса, policy из запроса, A-MSDU 1, timeout из запроса, bufsz = окно; 4) M7Disconnect при активной сессии — как M7-3,
  без DELBA и REO; 5) TID 0..15 принимать.

## H1 → H2 · REO
В 0.7.0.64-h1 (Select-String по ReoStatusRaw) у всех 17 UPDATE и обоих GET_STATS длина TLV 104. В 0.7.0.65 UPDATE проверяется по размеру полезной части слота, неизвестная длина — raw и остановка. Очередь статусов режется перед последним слотом, на переход в ноль идёт одна команда, затем новая проверка колец. Расстояние hp от tp по модулю. Ответы сверяются с pending по номеру, типу и TID. tests/h2_batch.c воспроизводит исходный тайм-аут, проверяет равенство, переход через границу, обратный порядок и дубликат.
