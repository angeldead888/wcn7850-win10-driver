# Передача разработки NCM865 — 10 декабря 2026

Windows 10 19044.7811, WCN7850/NCM865, PCI 17CB:1107 / 105B:E0F7 / REV_01. Текущее состояние и база — в разделе ниже. Успешный холодный путь PBL → SBL → M0 → AMSS → IPCR/QRTR/QMI → память → regdb/BDF → M3 → WLFW ready 0x0038. Получен через 4,58 мс после ACK M3. CAL_DONE не наблюдался. Обязательные настройки базы — feature_list=0x18, подписка cal_done_enable=1, board_id=0xFF при отсутствии board_info.

Ключевые файлы — [README](../../README.md), [откат](../../ROLLBACK.md), [план M3](m3-plan.md), [выжимка эталонов](reference-notes.md), [отчёт M2](mhi-0.7.0.22-m2-oem.md), [ETW](wdi-0.7.0.22-m2-oem.etl). Подписанный пакет — `build/diagnostic-package-0.7.0.22`, проверки и хеши — `build/package-0.7.0.22.txt`. Исходники — `src/`, модели — `tests/`, локальный qwz — `build/m2-reference/`. Перед началом прочитать также `../START-HERE.md`, учитывая более новое состояние README.

## Состояние на закрытие сессии (10.12.2026)

**База 0.7.0.35 / oem62.inf** (в `$Protected` вместе с oem47, 49, 50, 53, 58–61). M1–M4, M5a1 и M5a2 пройдены. Последний прогон — 22:57, [отчёт](mhi-0.7.0.35-m5a2.md), [пакет и хеши](package-0.7.0.35.txt). **DMA удержан: перед любым следующим прогоном обесточить ПК.** Маркер на месте.

Чем кончается путь сейчас: скан → «Xiaomi_11» XX:XX:XX:XX:XX:XX, 5220 МГц, 11NA_HT40 → VDEV_START (status 0) → PEER_CREATE → PEER_MAP2 (peer_id 2, hw_peer_id 11) → DEFAULT_ROUTING 3 → 17 REO-очередей → стоп через 2 с.

**Сборка 0.7.0.36 (M5b, шаги 9–13) готова, на железе не испытана**, не установлена: [пакет и хеши](package-0.7.0.36.txt), [раскладки](ref-layout-m5b-0.7.0.36.md), код `src/wmi_m5b.c`. AUTH → HEMU_MODE 0 → PEER_ASSOC → ASSOC_REQ → PEER_ASSOC с AID → SMPS → VDEV_UP → 2 с → стоп. Следующий шаг — прогон после обесточивания и подтверждения владельца. Сеть открытая, паролей в файлах нет. Не сверено с эталоном: состав ASSOC_REQ (нет ieee80211_output.c, см. reference-notes, M5b).

Решения ревьюера (10.12.2026):
- Идём в M5b, кредит WMI наблюдаем; **ожидание кредита > 1 с — разбор**. Сейчас тайм-аут в коде 3 с (как qwz), порога 1 с в коде нет.
- 0x601A = WMI_PEER_CREATE_CONF_EVENTID: оставляем сырым. Имена событий — только скриптом `tools/m4-symbols.ps1` ([таблица](../m4-symbols.md)).
- VDEV_START_RESP: первые 36 байт по qwz, хвост сырым; TLV < 36 — ошибка.

Открытые вопросы:
1. **Кредит в конце серии.** После последней команды M5a1 (0.7.0.34) и M5a2 (0.7.0.35) счётчик 1/2, кредит за 2 с не возвращается, хотя события от прошивки идут. После следующих команд он возвращается; в конце M4c и M4d счётчик 2/2. Причина не установлена. Смотреть `WmiCreditWaitBegin`/`WmiCreditWait` у первой команды M5b.
2. **Окно скана 808–1327 мс** (0.7.0.33): на 2437–2447 и 5280–5320 МГц ни одного MGMT_RX; хост не отставал ([разбор](m4d-window-0.7.0.33.md)). В 0.7.0.34 и 0.7.0.35 «LINK 2» @2437 пойман, значит не повторяется стабильно. Причина не установлена.
3. **D5b-исследование** — программный сброс без обесточивания ([план](../m1-windows-architecture-d5b.md)). Не начато; обязательно для релиза (M7), нужны отдельные задание и подтверждение.

Всё ниже — история; при расхождении верен этот раздел.

Каждому прогону предшествует подтверждённое полное обесточивание. Один запуск под ETW. После публикации DMA ничего доступного карте не освобождать до снятия питания, постоянный маркер запрещает повтор. Снимать только M2 через `clear-m2-marker.ps1 -ColdPowerRemoved` из PowerShell администратора после согласования и проверки блокировки в PBL. После последнего прогона DMA удержан, маркер восстановлен. Диагностический Open всё ещё возвращает ADAPTER_NOT_READY, PnP код 10 ожидаем даже при успешном M2.

**Обновление 10 декабря 2026 — сборка 0.7.0.25 (M3b, правки mem_reqs в `src/wmi_m3b.c`, `src/wdi_miniport.c`, `tests/m3b.c`).** Подписанный пакет `build/diagnostic-package-0.7.0.25`, проверки и хеши — [package-0.7.0.25.txt](package-0.7.0.25.txt). WDK /W4 /WX без предупреждений ([журнал](wdk-0.7.0.25.txt)), все 9 модельных тестов и DMA-прогон с OEM wlanfw20.mbn прошли ([вывод и скрипт](m3b-test-0.7.0.25/tests-output.txt)), InfVerif, Inf2Cat 10_VB_X64, подписи SYS/CAT и 6 членов каталога в порядке. Код сверх `DriverVer` не менялся. На железе не запускалось, не устанавливалось. Следующий шаг — ручной холодный прогон владельцем через `run-m3b.ps1 -Version 0.7.0.25` после плана и подтверждения. Правила работы — [CLAUDE.md](../../CLAUDE.md).

**Ложный СТОП gate 0.7.0.25 (14:25).** `run-m3b.ps1` установил 0.7.0.25 как oem48.inf, gate фактически пройден (Status=0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0, [XML](wdi-0.7.0.25-m3b-manual-gate.xml)), но скрипт остановился: UInt64 сравнивался с Int32-литералом 0xC0000021. Маркер не снимался. Исправлено на `0xC0000021L`, добавлен `-GateSelfTest <xml>` ([проверка](gate-selftest-0.7.0.25.txt)). Ручная попытка 14:34: ETW запущен (`build/wdi-0.7.0.25-m3b.etl`, без полезных событий), `clear-m2-marker.ps1` упал на `Get-Acl`, restart не выполнялся, маркер на месте. Скрипт маркера исправлен (ACL через открытый ключ), удаление не проверено. ПК выключен в 14:38 и загружен в 14:42; холодный M3b-прогон 0.7.0.25 ещё не выполнен.

**Прогон M3b 0.7.0.25 (14:48, oem48, `-SkipInstall`).** Gate, HTC READY (2 кредита, 2176 байт), HTT ep1, WMI ep2 пройдены. Остановка на первом WMI-событии SERVICE_AVAILABLE (`0xC000009C`). Причина — теги WMI в `wmi_m3b.c` были посчитаны вручную и завышены на 4 (563 вместо 559 и т. д.), ARRAY_UINT32 ожидался 16 байт, а прошивка шлёт 32. Кадр корректен, qwz и ath12k согласны. [Отчёт](mhi-0.7.0.25-m3b.md) · [Разбор](m3b-0.7.0.25-analysis.md)

**Сборка 0.7.0.26 (не испытана на железе).** Теги, id событий/команд и биты сервисов WMI генерируются `tools/wcn-constants.ps1` из qwzreg.h со сверкой ath12k в `src/wmi_tags.h` ([таблица](wmi-constants-0.7.0.26.md)). ARRAY_UINT32 в SERVICE_AVAILABLE: ≥16 байт, кратно 4, берутся первые 4 слова. Отказ разбора SERVICE_AVAILABLE не фатален, сырые байты идут в ETW `WmiServiceAvailableRaw`. Аудит HTC/HTT/QMI/QRTR/CE — [список](constants-audit-0.7.0.26.md). Расхождение одно, по имени: 0x38 у нас `WlfwFwInitDone`, в qwz `FW_READY_IND`; `WlfwFwReady=0x21` в qwz отсутствует. Окно/wake CE без локального эталона. Регресс `tests/m3b` на реальных кадрах 0.7.0.25 (`tests/frames`, дамп `tools/dump-etw-frame.ps1`). Пакет `build/diagnostic-package-0.7.0.26`, [проверки и хеши](package-0.7.0.26.txt). **M3b пройден на 0.7.0.26 (15:35, oem49).** SERVICE_AVAILABLE/READY/EXT/EXT2 разобраны, `MemoryRequests=0`, DP подготовлен, WMI INIT, WMI READY с MAC `XX:XX:XX:XX:XX:XX`, DBS, HTT version 3.157, `Status=0x0`. DMA удержан, маркер восстановлен, нужно обесточивание. [Отчёт](mhi-0.7.0.26-m3b.md)

**После 0.7.0.26 (не собрано в пакет).** Неизвестные WMI-события пишут первые 64 байта в ETW `WmiUnknownRaw`; проверена только компиляция WDK. [План M4](m4-plan.md), шаги M4a–M4d. Расхождения сверки qwz/ath12k для M4a ([отчёт](m4a-ref-check-0.7.0.27.md)) ревьюер разрешил в пользу qwz.

**Сборка 0.7.0.27 — M4a (не испытана на железе).** После HTT version: 4 RXDMA-кольца без буферов, у каждого свой слот hp/tp, проверка пересечения с DMA M3b. Затем HTT SRING_SETUP ×4 и RX_RING_SELECTION_CFG ×2, сырые H2T/T2H в ETW, стоп через 2 с, итог в `M4aTxCompletion` и `M4aStop`. Модуль `src/htt_m4a.c`, тест `tests/m4a.c` с байтовыми эталонами. Пакет `build/diagnostic-package-0.7.0.27`, [проверки и хеши](package-0.7.0.27.txt). На устройстве по-прежнему oem49 (0.7.0.26).

**M4a пройден на 0.7.0.27 (16:07, oem50).** 4 кольца без пересечений, 6 H2T отправлены и завершены (CE4 tail = posted), SYS_ERR нет, `Status=0x0`. Один T2H типа 0x30 пришёл до первого H2T, записан сырым. DMA удержан, маркер восстановлен, нужно обесточивание. [Отчёт](mhi-0.7.0.27-m4a.md) Инструменты: `tools/m4-symbols.ps1`, `tools/ref-layout.ps1` (сверка через MSVC, нужен смонтированный ISO).

Особенности сборки: в распакованном eWDK нет `um\x64` (kernel32.lib), для линковки модельных тестов смонтировать `<root>\EWDK-19041.iso` только для чтения (G:) и добавить `G:\Program Files\Windows Kits\10\Lib\10.0.19041.0\um\x64` в LIB, после — отмонтировать. Модельные тесты MSVC собираются с `/W4 /WX /wd4221` (C99-инициализация в `check.c`, `mhi_ring.c`). Подпись: `signtool sign /fd sha256 /s My /sha1 02AB070890BFDACBC8931D84E6B4680BB8418A16` из CurrentUser, прав администратора не требует, без метки времени; порядок — SYS, Inf2Cat, CAT.

Открытые вопросы — точные CE/shadow v3 и wake на Windows, время жизни сессии при отказе Open/Halt, обязательные DP/REO ресурсы перед WMI INIT. D5b и полноценный DMA-барьер обязательны для релиза. Одиночный SoC reset из D5 повторять без новых оснований нельзя. Протокол загрузки D4 и M2 сохранить. Linux-firmware остаётся запасным планом, необходимости в контрольном запуске после успеха OEM нет. Архитектура принята — постоянный 802.3 frontend, net80211 STA в драйвере, WDI на M8. Секреты хранить через DPAPI и исключить из ETW и репозитория.

**После 0.7.0.27.** oem50 принят базой и добавлен в ``. По T2H 0x30 ответа не требуется, формат тела в эталонах не описан; ревьюер решил игнорировать, как qwz ([разбор](t2h-0x30-0.7.0.27.md)).

**Сборка 0.7.0.28 — M4b (не испытана на железе).** После 2 с ожидания M4a: PDEV_SET_PARAM ×3, DFS offload, HTT PPDU_STATS_CFG ×2, MESH_MCAST, SCAN_CHAN_LIST (world, 24 канала), LRO. Перед каждой WMI-командой — ожидание кредита до 1 с (`WmiCreditWait`). Сырые TX и WMI RX — в `M4bRaw`. Стоп через 2 с после LRO (`M4TxCompletion`, `M4bStop`). set_antenna и IDLE_PS не шлются. Сверка: [ref-layout-m4b](ref-layout-m4b-0.7.0.28.md), [пакет](package-0.7.0.28.txt). На устройстве по-прежнему oem50 (0.7.0.27).

**Прогон 0.7.0.28 (16:47, oem51): M4b остановлен на 3-й команде.** PMF_QOS и DYNAMIC_BW отправлены (байты = эталон, MSI CE3 после каждой), но за 1006 мс не пришло ни одного RX и ни одного кредита WMI: `WmiCreditWait TimedOut=1`. SYS_ERR нет. DMA удержан, маркер восстановлен, нужно обесточивание. [Отчёт](mhi-0.7.0.28-m4b.md)

**Сборка 0.7.0.29 — только наблюдение M4b (не испытана на железе).** Разбор кода ([отчёт](m4b-credit-analysis-0.7.0.29.md)): ожидание кредита опрашивает RX CE1/CE2 каждые ≤10 мс, буферы CE2 (62 из 64) пополняются после каждого кадра, заголовок HTC как в qwz — причина не найдена. Изменения: тайм-аут кредита 3 с (qwz.c:16811); при тайм-ауте — ETW `M4bTimeoutMhi` (MHISTATUS, EE, события MHI/SYS_ERR за M4b), `M4bTimeoutCe` (CE1, CE2, CE3: posted/consumer, свободные RX, writeback, сырые регистры head+0/+4), хвост CE3; `M4bHostEvent` на каждое событие MHI в M4b. Последовательность и байты M4b не менялись. [Пакет](package-0.7.0.29.txt). На устройстве oem51 (0.7.0.28).

**Прогон 0.7.0.29 (17:46, oem52): кредит не вернулся и за 3 с.** PMF_QOS и DYNAMIC_BW забраны картой (CE3 tail = posted = 4), но ни одного кадра по CE1/CE2, ни кредита, ни события MHI. MHISTATUS 0x201, EE AMSS, SYS_ERR нет. Кольца CE1/CE2 согласованы (writeback = регистры, 62 свободных RX CE2). После M4a прошивка не прислала ничего. DMA удержан, маркер восстановлен, нужно обесточивание. [Отчёт](mhi-0.7.0.29-m4b.md)

**Сборка 0.7.0.30 — M4a с буферами refill (не испытана на железе).** qwz и ath12k наполняют rx_refill_buf до HTT SRING_SETUP (ещё до HTC), у нас кольца были пустыми ([разбор](m4a-buffers-ref-0.7.0.30.md)). Теперь перед SRING_SETUP: 4095 буферов × 2048 байт ниже 4 ГБ (8 блоков по 1 МБ), RBM 6, cookie RX SPT, hp-слот 8190; удерживаются до обесточивания. mac_buf и err_dst без буферов, SPT нулевой, MONITOR_STATUS (только ath12k) не добавлены. При тайм-ауте кредита — также `M4bTimeoutM4aSlots`. M4b не менялся. [Пакет](package-0.7.0.30.txt). На устройстве oem52 (0.7.0.29).

**M4b пройден на 0.7.0.30 (18:14, oem53).** 4095 буферов refill выставлены до SRING_SETUP. Все 9 сообщений M4b отправлены, кредиты WMI возвращаются за ≤0,4 мс, после стопа 2/2. CE3 и CE4 завершены, `Status=0x0`, SYS_ERR нет. Одно неизвестное WMI-событие 0x1D00A (WLAN_FREQ_AVOID по m4-symbols) записано сырым. DMA удержан, маркер восстановлен, нужно обесточивание. Ревьюер принял 0.7.0.30 / oem53 базой, oem53 добавлен в `$Protected`.

**Прогон 0.7.0.35 (22:57, oem62): M5a2 — шаги пройдены, кредиты в конце 1/2.** VDEV_START_RESP status 0; PEER_MAP2 через 4 мс: peer_id 2, MAC «Xiaomi_11», hw_peer_id 11; DEFAULT_ROUTING и 17 REO-очередей отправлены (19/19), SYS_ERR 0, тайм-аутов кредита 0. Последний кредит WMI за 2 с не вернулся (как в 0.7.0.34), причина не установлена. Новое событие 0x601A = WMI_PEER_CREATE_CONF (скрипт). oem62 принят базой и защищён от удаления. [Отчёт](mhi-0.7.0.35-m5a2.md)

**M5a2 (0.7.0.35) собран.** База 0.7.0.34/oem61 (добавлен в `$Protected`). После M5a1 — шаги qwz_mac_station_add (qwz.c:23736): PEER_CREATE (+ MLO-хвост) → ожидание PEER_MAP/MAP2 для BSSID на vdev 0 до 3 с → PEER_SET_PARAM DEFAULT_ROUTING = 3 → 17 × (дескриптор REO-очереди + PEER_REORDER_QUEUE_SETUP), блок 8320 байт < 4 ГБ удерживается до обесточивания. Затем 2 с наблюдения, `M5a2Stop`/`M5aStop Done`. Стоп-условия: BSS не 5220 МГц/11NA_HT40 (`BssMismatch`), TLV VDEV_START_RESP < 36 (`RespShort`; ≥ 36 — хвост сырым в `M5aVdevStartRespTail`), нет PEER_MAP (`PeerMapTimeout`), нет кредита 3 с (`CreditTimeout`). Каждое ожидание кредита — `WmiCreditWaitBegin` + `WmiCreditWait`. 0x4011 = WMI_PDEV_HW_MODE_TRANSITION_EVENTID по скрипту ([m4-symbols](../m4-symbols.md)). Выводы — reference-notes, раздел M5a2; раскладки — [ref-layout-m5a2](ref-layout-m5a2-0.7.0.35.md) (rx_bitmap 8/9 слов не затрагивает поля, которые пишет хост). Проверки п.6 пройдены — [package-0.7.0.35](package-0.7.0.35.txt). Дальше: план прогона, подтверждение владельца.

**Прогон 0.7.0.34 (22:15, oem61): M5a1 — успех.**
- Скан COMPLETED; «Xiaomi_11» найден в первом скане.
- BEACON_INTERVAL → rate → VDEV_START → VDEV_START_RESP: статус 0 через 129 мс → rate. Все 6 команд отправлены.
- SYS_ERR 0. После старта vdev кадры с 5220 МГц идут непрерывно.

**Расхождение:** «Xiaomi_11» (XX:XX:XX:XX:XX:XX) вещает на **5220 МГц, канал 44, HT40+**, а не на 2,4 ГГц. Решение: 11NA_HT40, центр 5230, rate 0x10000003 (OFDM 6 Мбит/с).
- RESP TLV длиной 56 байт: больше, чем у qwz (36) и ath12k (40).
- Счётчики: CE2 backlog ≤ 1, интервал опроса ≤ 26 мс.
- Кредит за последнюю команду не вернулся за 2 с.

Вопросы ревьюеру — в [отчёте](mhi-0.7.0.34-m5a.md). DMA удержан, нужно обесточивание. Откат: `-Rollback -PublishedInf oem61.inf`. Для следующей сборки добавить oem61.inf в `$Protected`.

**M5a1 (0.7.0.34) собран.** Порядок как в qwz_auth (qwz.c:24367–24423):
- скан M4d2 → лучший по SNR кадр с SSID ровно «Xiaomi_11» (если нет — один повтор скана, затем стоп);
- BEACON_INTERVAL → MGMT/BEACON_RATE → VDEV_START → VDEV_START_RESP (≤ 1 с) → MGMT/BEACON_RATE;
- 2 с пассивно, затем M5aStop.

PEER_CREATE и дальше — M5a2. Режим канала и скорость считаются по net80211/qwz (выводы — reference-notes, раздел M5a; файлы net80211 и if_qwz_pci.c целиком, SOURCE.txt). Пассивные счётчики CE2/интервала опроса — в M4dStop/M5aStop. Расхождение для ревьюера: qwz задаёт C_SHPREAMBLE (if_qwz_pci.c:982), то есть для 2/5,5/11 Мбит/с был бы SP; по ответу на предложение 2 берём LP и ставим флаг в ETW (для 1 Мбит/с разницы нет). Раскладки: [ref-layout-m5a1](ref-layout-m5a1-0.7.0.34.md) (resp event: qwz 36 / ath12k 40 байт). Проверки п.6 пройдены — [package-0.7.0.34](package-0.7.0.34.txt). База — 0.7.0.33/oem60 (в `$Protected`).

**M4 закрыт (ревьюер), база 0.7.0.33/oem60 в `$Protected`.** Окно 808–1327 мс без кадров ([разбор](m4d-window-0.7.0.33.md)): хост не отставал, ≤2 WMI на MSI, 0–1 мс до разбора, CE2 не копил. Паузы — пребывание на канале без кадров от прошивки. В окне 35 DIAG и 7 CHAN_INFO. Точной занятости CE2 по индексам в ETW нет — для этого пассивные счётчики в M5a. План M5 (код не писался): [m5-plan](m5-plan.md) — M5a VDEV_START + PEER_CREATE/PEER_MAP + REO queues; M5b auth/assoc через MGMT_TX_SEND + PEER_ASSOC + VDEV_UP; M5c данные TCL/REO и hal_rx_desc_wcn7850. Для M5 владелец даст открытую гостевую сеть; до M5b нужны её SSID, BSSID и канал (проверить сканом M4d).

**Прогон 0.7.0.33 (21:30, oem60): M4d2 — частичный успех.** Скан 24 каналов дошёл до COMPLETED (reason 0) за 2518 мс. Радиочасти 2.4 и 5 ГГц шли парами (DBS). 23 beacon, 17 пар BSSID/частота; LINK 5 XX:XX:XX:XX:XX:XX @5220 пойман (SNR 53). **LINK 2 @2437 не пойман**: с +808 до +1327 мс (2437–2447 и 5280–5320) MGMT_RX не было вообще. Все 0x7001 разобраны, затора и ошибок нет, кредиты 2/2, SYS_ERR 0. Причина не определена — вопрос ревьюеру. DMA удержан, нужно обесточивание. Откат: `-Rollback -PublishedInf oem60.inf`. [Отчёт с таблицей BSSID](mhi-0.7.0.33-m4d.md)

**M4d2 (0.7.0.33) собран.** Тот же START_SCAN, но со всеми 24 каналами world из SCAN_CHAN_LIST (таблица частот общая). Таймаут COMPLETED 25 с. Успех: COMPLETED и beacon «LINK 2» XX:XX:XX:XX:XX:XX @2437 + «LINK 5» XX:XX:XX:XX:XX:XX @5220 (M4dStop TargetLink2/TargetLink5); в отчёте таблица всех BSSID. Проверки п.6 пройдены — [package-0.7.0.33](package-0.7.0.33.txt). База — 0.7.0.32/oem59 (в `$Protected`). 0x1D011 = DIAG, 0x4002 = CHAN_INFO — не разбираются.

**Прогон 0.7.0.32 (21:04, oem59): M4d1 успешен.** START_SCAN передан, кредит был сразу. SCAN_EVENT: STARTED → FOREIGN_CHAN 2437 → COMPLETED (reason 0) за 157 мс. Пришло 4 beacon, среди них XX:XX:XX:XX:XX:XX «LINK 2» (SNR 47, RSSI -49). Кредиты 2/2, SYS_ERR 0. Неразобранные события записаны сырыми: 0x1D011 ×7 (~1,5 КБ), 0x4002 ×2 — вопрос ревьюеру. DMA удержан, нужно обесточивание. Откат: `-Rollback -PublishedInf oem59.inf`. [Отчёт](mhi-0.7.0.32-m4d.md)

**M4d1 (0.7.0.32) собран.** После окна M4c один пассивный START_SCAN на 2437 МГц (значения qwz_wmi_start_scan_init), ожидание COMPLETED до 25 с, ETW M4dScanEvent / M4dMgmtRx (BSSID, SSID, частота, SNR, первые 64 байта) / M4dStop. Успех: STARTED → COMPLETED и beacon XX:XX:XX:XX:XX:XX «LINK 2» (TargetBeacons ≥ 1). Проверки п.6 пройдены — [package-0.7.0.32](package-0.7.0.32.txt), раскладки — [ref-layout-m4d](ref-layout-m4d-0.7.0.32.md). База — 0.7.0.31/oem58 (в `$Protected`); oem54–57 — пакеты Blackmagic DaVinci/Fairlight, не наши. 0x1D00A = WLAN_FREQ_AVOID, не разбирается. Дальше: подтверждение прогона владельцем.

**Прогон 0.7.0.31 (20:32, oem58): M4c успешен.** M4b 11/11, M4c 11/11, кредиты WMI 2/2, TimedOut=0 у всех 20 ожиданий, SYS_ERR 0, caps Bands=0x3 и маски 0x3 (= регресс). После RTS пришло неизвестное событие 0x1D00A (16 байт, сырые в ETW) — вопрос ревьюеру. DMA удержан, нужно обесточивание. Откат: `-Rollback -PublishedInf oem58.inf`. [Отчёт](mhi-0.7.0.31-m4c.md)

**M4c (0.7.0.31) собран.** По ответам на [m4c-questions](m4c-questions-0.7.0.31.md): разбор caps SERVICE_READY/EXT как qwz (регресс на сырых кадрах 0.7.0.30), set_antenna в M4b между MESH_MCAST и SCAN_CHAN_LIST, затем M4c: VDEV_CREATE STA, параметры vdev, STA PS, PS_MODE DISABLED, TXPOWER 80, RTS 2312; стоп через 2 с (ETW M4cStop). Проверки п.6 пройдены — [package-0.7.0.31](package-0.7.0.31.txt), раскладки — [ref-layout-m4c](ref-layout-m4c-0.7.0.31.md). Дальше: план прогона, затем ждать подтверждения владельца. Критерий успеха: кредиты 2/2, нет SYS_ERR, события сырыми. [Отчёт M4b](mhi-0.7.0.30-m4b.md)

## Таблица «Пройдено» из HANDOFF (перенесена 12.12.2026)
## Пройдено (отчёты — `build/mhi-<версия>-*.md`)
| Этап | Сборка | Итог |
|---|---|---|
| M5b | 0.7.0.37 / oem63 | AUTH, ASSOC, VDEV_UP |
| M5c1, M5c2 | 39 / oem65, 40 / oem66 | приём; TX, DHCP OFFER |
| M5c3 шаги 1–4, **M5 закрыт** | 41–43 / oem67–69 | link up, DHCP, ping 20/20, Disable/Enable без BSOD |
| M6 шаг 0 | без прогона | `wpa.c`, `wpa_cng.c` |
| M6 шаг 1 | 44 / oem70 | ASSOC в RSN, M1 ×4 |
| M6 шаг 2 | 45 / oem71 | 4-way до M4 |
| M6 шаг 3 | 46 / oem72 | PTK и GTK status 0, multicast расшифрован, LLC по смещению 0 |
| M6 шаг 4 | 47 / oem73 | DHCP и ping 20/20 по WPA2 |

База для отката — 0.7.0.43 / oem69. План M6 — [m6-plan.md](m6-plan.md).
- Открытый вопрос, снят из HANDOFF 12.12.2026: окно скана 808–1327 мс без кадров (0.7.0.33), нестабильно.


## HANDOFF на 12.12.2026 до ревизии после M6 (перенесён целиком)

### HANDOFF — WCN7850/NCM865, 12.12.2026

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила: [CLAUDE.md](../../CLAUDE.md).
Справка: [build/notes/INDEX.md](../notes/INDEX.md). История: `build/archive/HANDOFF-history.md`.

#### Сейчас
- **M6 шаг 4 пройден на 0.7.0.47 / oem73.inf**, 12.12.2026 02:13: ping 20/20, TX 136/136, unicast расшифрован, LLC по смещению 0 ([отчёт](mhi-0.7.0.47-m6-4.md)). Банк 0x4A02 достаточен.
- **Шаг 5a пройден на 0.7.0.49 / oem75.inf**, 12.12 11:49 ([отчёт](../mhi-0.7.0.49-m6-5a.md)): ping 100/100, DropReplay 0, unicast-кандидатов 0, PN LE, R0 чисто. Связь 180 с, `-PingCount 100`.
- **Шаг 5b пройден на 0.7.0.50 / oem76.inf**, 12.12 17:06 ([отчёт](../mhi-0.7.0.50-m6-5b2.md)): 5 смен GTK (KeyId 1↔2), INSTALL_KEY 0, Group 2 Ok, multicast по новому ключу, DropReplay 0, ping 250/250. Первый прогон 14:27 — invalid MIC (пароль) ([отчёт](../mhi-0.7.0.50-m6-5b.md)). Точка: `tools/ap-check.ps1` (Restart/Check/Tail, пароль вводит владелец).
- **DMA удержан с прогона 0.7.0.50 (17:06 12.12): перед любым прогоном обесточить ПК.** До этого не усыплять. Маркер на месте.
- Последний прогон — 0.7.0.50 / oem76.inf. Защищены (`$Protected`): oem47, 49, 50, 53, 58–63, 65–72; oem73–76 — после ревью.

#### Пройдено
M5 закрыт на 0.7.0.43 (link up, DHCP, ping, Disable/Enable); M6 шаги 1–4 — 0.7.0.44–47 (RSN, 4-way, PTK+GTK, ping по WPA2); 5a — 0.7.0.49 (0.7.0.48: DropReplay 1). Таблица — в архиве истории, отчёты `build/mhi-<версия>-*.md`.
База для отката — 0.7.0.43 / oem69. План M6 — [m6-plan.md](m6-plan.md).

#### Готово впрок (в драйвер не подключено)
- **M7:** [план сброса D5b](../m7-d5b-plan.md), прогоны R0–R6. Дополнено после peers-review (0x3008, MHI RESET, PBL, карантин, выключение Windows).
- **Кольцо команд REO:** `src/reo_cmd.c`, константы `src/reo_regs.h` (только `tools/reo-constants.ps1`), тест `tests/reo.c`, [проект](../notes/reo-cmd.md). Прогоны REO-1 (GET_QUEUE_STATS TID 0) → REO-2 (PN на 17 очередей) → REO-3 (ADDBA).
- **Сверка выводов 19–20:** [таблица](../peers-check-19-20.md): 11 совпадает, 3 расходится (offset 400, банк TX, encrypt_type), 1 не применимо.

#### Порядок дальше (ревьюер, 12.12)
Каждый пункт — отдельное задание после ревью: 5a (0.7.0.49) → 5b (0.7.0.50) → отказ на ADDBA → D5b R0 → R1 → R2 → R3. R0 (только чтение, без записей в карту, 0x1F8060C не читать) можно совместить со сборкой 5a. База BHIe — из регистра, не 0x224 — стоп. Смена PTK — в M7, с переподключением.

#### Открытые вопросы
1. Ping ~110 мс: вероятно, не отвечаем на ADDBA ([разбор](../ping-116-4.md)); путь — REO-3.
2. Кредит WMI 1/2 в конце серии: через 15 с было 2/2 (0.7.0.38). Ожидание > 1 с — разбор (в коде 3 с).
3. Перезагрузка 11.12 15:24, причина не установлена ([отчёт](reboot-2026-12-11.md)). AutoReboot=0, CrashDumpEnabled=3 (было 1 и 7).
4. Не проверено: порядок байтов RSC, нагрузка и крупные пакеты.

#### Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA.
- На ПК владельца ничего не запускать без его задания (ping, службы, настройки сети).
- Код 10 ожидаем только при маркере (gate, загрузка Windows) и после Halt.
- PMK — через временный раздел `Services\wcn7850\WpaKey` (`State` закрыт TrustedInstaller). Секреты через DPAPI, не в ETW и не в файлы.
- 0x601A и 0x30 (T2H) не разбирать; имена событий — `tools/m4-symbols.ps1`.
- VDEV_START_RESP: 36 байт по qwz, хвост сырым; TLV < 36 — ошибка.
- Одиночный SoC reset (D5) не повторять. Протокол загрузки D4/M2 сохранить.


---

# HANDOFF — WCN7850/NCM865, 12.12.2026 (после закрытия M6)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- **0.7.0.50 / oem76.inf** ([пакет](build/package-0.7.0.50.txt), [отчёт 5b](build/mhi-0.7.0.50-m6-5b2.md)); до неё 0.7.0.49 / oem75.
- **DMA удержан с 17:06 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–76. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 49–50 в `build/`, раньше — в архиве)
- M1 — 0.7.0.16: QRTR/QMI, ответ WLFW.
- M2 — 0.7.0.22: OEM-прошивка, память, BDF, WLFW ready.
- M3 — 0.7.0.23/26: CE/HTC, WMI READY, MAC XX:XX:XX:XX:XX:XX.
- M4 — 0.7.0.27–33: кольца DP с refill, pdev, VDEV_CREATE, скан.
- M5 — 0.7.0.34–43: VDEV_START, PEER, AUTH/ASSOC, RX/TX, DHCP, ping, Disable/Enable.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном-точкой ~110 мс через раз — вероятно, не отвечаем на ADDBA ([разбор](build/ping-116-4.md)); с точкой Ubuntu — 15 мс в среднем. Путь — REO-3.
2. Нет deauth при завершении: точка держит станцию до смены GTK без ответа (deauth 16).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35); ожидание > 1 с — разбор (в коде 3 с).
5. Перезагрузка 11.12 15:24, причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 300 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок (не подключено)
- REO: `src/reo_cmd.c`, `src/reo_regs.h` (`tools/reo-constants.ps1`), `tests/reo.c`, [проект](build/notes/reo-cmd.md).
- [План M7](build/m7-plan.md); сброс D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 читается в каждом прогоне, чисто).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** ноутбук Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, канал 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** вход по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, проверено 12.12). Ноутбук live: после его перезагрузки ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart`; пока с PubkeyAuthentication=no — пароль вводит владелец.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`. Пакет уже в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** `<root>\ewdk-build.tmp.cmd`; ISO для тестов — H: ([build.md](build/notes/build.md)).



---
<!-- HANDOFF до сборки 0.7.0.52 -->
# HANDOFF — WCN7850/NCM865, 12.12.2026 (M7-1 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- **0.7.0.50 / oem76.inf** ([пакет](build/package-0.7.0.50.txt), [отчёт 5b](build/mhi-0.7.0.50-m6-5b2.md)); до неё 0.7.0.49 / oem75.
- **0.7.0.51 / oem77.inf — M7-1 пройден** ([пакет](build/package-0.7.0.51.txt), [отчёт](build/mhi-0.7.0.51-m7-1.md)): REO ×4 = 0,
  статусов 0, ping 300/300, 5 смен GTK, DropReplay 0. Точка Ubuntu шлёт ADDBA TID 0 (16×, MGMT_RX), без ответа — DELBA 37.
- **DMA удержан с 18:00 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–76 (oem77 не внесён). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 50–51 в `build/`, раньше — в архиве)
- M1 — 0.7.0.16: QRTR/QMI, ответ WLFW.
- M2 — 0.7.0.22: OEM-прошивка, память, BDF, WLFW ready.
- M3 — 0.7.0.23/26: CE/HTC, WMI READY, MAC XX:XX:XX:XX:XX:XX.
- M4 — 0.7.0.27–33: кольца DP с refill, pdev, VDEV_CREATE, скан.
- M5 — 0.7.0.34–43: VDEV_START, PEER, AUTH/ASSOC, RX/TX, DHCP, ping, Disable/Enable.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном-точкой ~110 мс через раз — вероятно, не отвечаем на ADDBA ([разбор](build/ping-116-4.md)); с точкой Ubuntu — 15 мс в среднем. Путь — REO-3; ADDBA приходит MGMT_RX.
2. Нет deauth при завершении: точка держит станцию до смены GTK (deauth 16); после этапа карта ещё шлёт кадры (0.7.0.51).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35); ожидание > 1 с — разбор (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `WcnReoCmd*` не вызываются (M7-2+); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События M7-1 — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** ноутбук Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, канал 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (пароль — владелец); 12.12 ap-check.sh шёл по ключу.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`. Пакет уже в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** `<root>\ewdk-build.tmp.cmd`; ISO для тестов — буква в `WCN_ISO` (12.12 — G:), [build.md](build/notes/build.md).



---
<!-- HANDOFF до прогона 0.7.0.52 -->
# HANDOFF — WCN7850/NCM865, 12.12.2026 (M7-2: 0.7.0.52 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50 / oem76 (M6 шаг 5b) — в архиве.
- **0.7.0.51 / oem77.inf — M7-1 пройден** ([пакет](build/package-0.7.0.51.txt), [отчёт](build/mhi-0.7.0.51-m7-1.md)): REO ×4 = 0,
  статусов 0, ping 300/300, 5 смен GTK, DropReplay 0. Точка Ubuntu шлёт ADDBA TID 0 (16×, MGMT_RX), без ответа — DELBA 37.
- **0.7.0.52 — M7-2, не испытан** ([пакет](build/package-0.7.0.52.txt), [план](build/run-plan-0.7.0.52.md)): одна GET_QUEUE_STATS TID 0
  между AfterPing и link down, опрос статуса ≤ 1 с, tp 28; счёт TID 0, RxDecrypt1, время строк ping.
- **DMA удержан с 18:00 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–76 (oem77 не внесён). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 51 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1 — 0.7.0.51: REO наблюдение.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Нет deauth при завершении: точка держит станцию до смены GTK (deauth 16); после этапа карта ещё шлёт кадры (0.7.0.51).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.52 одна `WcnReoCmdQueueStats`; Pn/Ba не вызываются; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (пароль — владелец); 12.12 ap-check.sh шёл по ключу.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


---

# HANDOFF — WCN7850/NCM865, 12.12.2026 (M7-2 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50 / oem76 (M6 шаг 5b) — в архиве.
- **0.7.0.51 / oem77.inf — M7-1 пройден** ([пакет](build/package-0.7.0.51.txt), [отчёт](build/mhi-0.7.0.51-m7-1.md)): REO ×4 = 0,
  статусов 0, ping 300/300, 5 смен GTK, DropReplay 0. Точка Ubuntu шлёт ADDBA TID 0 (16×, MGMT_RX), без ответа — DELBA 37.
- **0.7.0.52 / oem78.inf — M7-2 пройден** ([пакет](build/package-0.7.0.52.txt), [отчёт](build/mhi-0.7.0.52-m7-2.md)): GET_QUEUE_STATS TID 0
  Success 16 мс, num_mpdu 329 = unicast Windows; ping 300/300, 6 GTK. Наш M7Tid0 = 0: бита QoS в fc нет — чинить.
- **DMA удержан с 18:52 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–76 (oem77, oem78 не внесены). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 51–52 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Нет deauth при завершении: точка держит станцию до смены GTK (deauth 16); после этапа карта ещё шлёт кадры (0.7.0.51).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.52 одна `WcnReoCmdQueueStats`; Pn/Ba не вызываются; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (пароль — владелец); 12.12 ap-check.sh шёл по ключу.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).

---

# HANDOFF — WCN7850/NCM865, 12.12.2026 (M7-3: 0.7.0.53 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–51 (M6 шаг 5b, M7-1) — в архиве.
- **0.7.0.52 / oem78.inf — M7-2 пройден** ([пакет](build/package-0.7.0.52.txt), [отчёт](build/mhi-0.7.0.52-m7-2.md)): GET_QUEUE_STATS TID 0
  Success 16 мс, num_mpdu 329 = unicast Windows; ping 300/300, 6 GTK. M7Tid0 = 0 (бита QoS в fc нет) — не чинить в M7-3.
- **0.7.0.53 — M7-3 собран, не испытан** ([пакет](build/package-0.7.0.53.txt), [план](build/run-plan-0.7.0.53.md)): M7Disconnect в конце окна
  ([порядок](build/notes/wmi-mgmt.md), ≤ 9 с), пассивно M7MpduStart ×20. Ждёт подтверждения.
- **DMA удержан с 18:52 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–78. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 52 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Нет deauth при завершении (точка держит станцию до смены GTK) — M7-3 (0.7.0.53) решает, не испытано.
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.52 одна `WcnReoCmdQueueStats`; Pn/Ba не вызываются; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (пароль — владелец); 12.12 ap-check.sh шёл по ключу.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).

---
## Версия до сборки 0.7.0.54 (13.12.2026)
# HANDOFF — WCN7850/NCM865, 12.12.2026 (M7-3 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–51 (M6 шаг 5b, M7-1) — в архиве.
- **0.7.0.52 / oem78.inf — M7-2 пройден** ([пакет](build/package-0.7.0.52.txt), [отчёт](build/mhi-0.7.0.52-m7-2.md)): GET_QUEUE_STATS TID 0
  Success 16 мс, num_mpdu 329 = unicast Windows; ping 300/300, 6 GTK.
- **0.7.0.53 / oem79.inf — M7-3 пройден** ([пакет](build/package-0.7.0.53.txt), [отчёт](build/mhi-0.7.0.53-m7-3.md)): все 8 шагов M7Stop
  статус 0 за 12 мс, deauth ACK, UNMAP2/DELETE_RESP/STOPPED; ping 300/300, 5 GTK. Точка: deauthenticated, потом ошибок 0. M7Tid0: fc из nwifi.
- **DMA удержан с 22:19 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–78. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 52 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Нет deauth при завершении (точка держит станцию до смены GTK) — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.52 одна `WcnReoCmdQueueStats`; Pn/Ba не вызываются; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (пароль — владелец); 12.12 ap-check.sh шёл по ключу.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).



===== HANDOFF до AP-SAVE (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-4 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–52 (M6 шаг 5b, M7-1, M7-2) — в архиве.
- **0.7.0.53 / oem79.inf — M7-3 пройден** ([пакет](build/package-0.7.0.53.txt), [отчёт](build/mhi-0.7.0.53-m7-3.md)): все 8 шагов M7Stop
  статус 0 за 12 мс, deauth ACK, UNMAP2/DELETE_RESP/STOPPED; ping 300/300, 5 GTK. Точка: deauthenticated, потом ошибок 0.
- **0.7.0.54 — M7-4 собран, не прогонялся** ([пакет](build/package-0.7.0.54.txt)): 16 × UPDATE_RX_QUEUE PN (TID 0..15) после PTK,
  GET_QUEUE_STATS TID 0/16, ReoErrRaw из REO2SW0/WBM2SW3. DA_MCBC: qwz и ath12k расходятся — читаются обе, групповой = стоп.
- **DMA удержан с 22:19 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–79. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 53 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз; 0.7.0.53: пик 898 мс между ADDBA и DELBA — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.54 `M7ReoBatch` (UpdatePn, QueueStats); Ba не вызывается; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (копия `build/ap/start-ap.sh`, hostapd пишет только в `~/ap.log`); конфиг в `/run/gtk-test-ap.*` — через `sudo -n`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (пароль — владелец); 12.12 ap-check.sh шёл по ключу.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


===== HANDOFF до AP-RESTORE (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-4 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–52 (M6 шаг 5b, M7-1, M7-2) — в архиве.
- **0.7.0.53 / oem79.inf — M7-3 пройден** ([пакет](build/package-0.7.0.53.txt), [отчёт](build/mhi-0.7.0.53-m7-3.md)): все 8 шагов M7Stop
  статус 0 за 12 мс, deauth ACK, UNMAP2/DELETE_RESP/STOPPED; ping 300/300, 5 GTK. Точка: deauthenticated, потом ошибок 0.
- **0.7.0.54 — M7-4 собран, не прогонялся** ([пакет](build/package-0.7.0.54.txt)): 16 × UPDATE_RX_QUEUE PN (TID 0..15) после PTK,
  GET_QUEUE_STATS TID 0/16, ReoErrRaw из REO2SW0/WBM2SW3. DA_MCBC: qwz и ath12k расходятся — читаются обе, групповой = стоп.
- **DMA удержан с 22:19 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–79. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 53 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз; 0.7.0.53: пик 898 мс между ADDBA и DELBA — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.54 `M7ReoBatch` (UpdatePn, QueueStats); Ba не вызывается; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12: свисток DOWN/managed с ~22:38 12.12, hostapd жив.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


===== HANDOFF до отчёта M7-4 (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-4 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–52 (M6 шаг 5b, M7-1, M7-2) — в архиве.
- **0.7.0.53 / oem79.inf — M7-3 пройден** ([пакет](build/package-0.7.0.53.txt), [отчёт](build/mhi-0.7.0.53-m7-3.md)): все 8 шагов M7Stop
  статус 0 за 12 мс, deauth ACK, UNMAP2/DELETE_RESP/STOPPED; ping 300/300, 5 GTK. Точка: deauthenticated, потом ошибок 0.
- **0.7.0.54 — M7-4 собран, не прогонялся** ([пакет](build/package-0.7.0.54.txt)): 16 × UPDATE_RX_QUEUE PN (TID 0..15) после PTK,
  GET_QUEUE_STATS TID 0/16, ReoErrRaw из REO2SW0/WBM2SW3. DA_MCBC: qwz и ath12k расходятся — читаются обе, групповой = стоп.
- **DMA удержан с 22:19 12.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–79. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 53 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз; 0.7.0.53: пик 898 мс между ADDBA и DELBA — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.54 `M7ReoBatch` (UpdatePn, QueueStats); Ba не вызывается; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


===== HANDOFF до сборки 0.7.0.55 (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-4 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–52 (M6 шаг 5b, M7-1, M7-2) — в архиве.
- **0.7.0.53 / oem79.inf — M7-3 пройден** ([пакет](build/package-0.7.0.53.txt), [отчёт](build/mhi-0.7.0.53-m7-3.md)): все 8 шагов M7Stop
  статус 0 за 12 мс, deauth ACK, UNMAP2/DELETE_RESP/STOPPED; ping 300/300, 5 GTK. Точка: deauthenticated, потом ошибок 0.
- **0.7.0.54 / oem80.inf — M7-4 пройден** ([пакет](build/package-0.7.0.54.txt), [отчёт](build/mhi-0.7.0.54-m7-4.md)): PN TID 0..15
  16/16 Success за 13 мс (PTK → PN → GTK → AUTHORIZE); QS TID 0 PN 329 = хост, TID 16 — 0; PnCheckFailed 0; ping 300/300, 5 GTK.
- **DMA удержан с 11:11 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–79; при следующей сборке добавить 80. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 53–54 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1/2 — 0.7.0.51–52: REO наблюдение, GET_QUEUE_STATS.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз; 0.7.0.53: пик 898 мс между ADDBA и DELBA — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Путь — REO-3 (ADDBA — MGMT_RX).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: с 0.7.0.54 `M7ReoBatch` (UpdatePn, QueueStats); Ba не вызывается; `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


===== HANDOFF до отчёта 0.7.0.55 (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-5 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–53 (M6 шаг 5b, M7-1…M7-3: отключение станции) — в архиве.
- **0.7.0.54 / oem80.inf — M7-4 пройден** ([пакет](build/package-0.7.0.54.txt), [отчёт](build/mhi-0.7.0.54-m7-4.md)): PN TID 0..15
  16/16 Success за 13 мс (PTK → PN → GTK → AUTHORIZE); QS TID 0 PN 329 = хост, TID 16 — 0; PnCheckFailed 0; ping 300/300, 5 GTK.
- **0.7.0.55 — M7-5 собран, не прогонялся** ([пакет](build/package-0.7.0.55.txt), [план](build/run-plan-0.7.0.55.md)): ADDBA после AUTHORIZE —
  REO {окно, SSN} → REORDER_QUEUE_SETUP → ADDBA Response (MGMT_TX, slot 1, desc 3) → ACK; повтор и DELBA — стоп.
- **DMA удержан с 11:11 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–80. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 54 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…4 — 0.7.0.51–54: REO, GET_QUEUE_STATS, отключение, PN в REO.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз; 0.7.0.53: пик 898 мс между ADDBA и DELBA — вероятно, нет ответа на ADDBA ([разбор](build/ping-116-4.md)); с Ubuntu ~15 мс. Проверка — прогон 0.7.0.55 (M7-5).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


===== HANDOFF до сборки 0.7.0.56 (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-5 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–53 (M6 шаг 5b, M7-1…M7-3: отключение станции) — в архиве.
- **0.7.0.54 / oem80.inf — M7-4 пройден** ([отчёт](build/mhi-0.7.0.54-m7-4.md)): PN в REO TID 0..15, 16/16 Success; PnCheckFailed 0.
- **0.7.0.55 / oem81.inf — M7-5 пройден** ([пакет](build/package-0.7.0.55.txt), [отчёт](build/mhi-0.7.0.55-m7-5.md)): ADDBA TID 0 принят —
  REO {64, SSN 1} Success 12 мс → REORDER_SETUP → Response ACK; точка больше не шлёт ADDBA/DELBA; ping 300/300, 2–41 мс, 5 GTK.
- **DMA удержан с 11:40 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–80; при следующей сборке добавить 81. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 54–55 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…4 — 0.7.0.51–54: REO, GET_QUEUE_STATS, отключение, PN в REO.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping с телефоном ~110 мс через раз; 0.7.0.53: пик 898 мс между ADDBA и DELBA. С Ubuntu ~15 мс. 0.7.0.55: сессия BA принята, пиков > 100 мс нет (макс. 41 мс). Новое: GroupUp 0 при PnOkGroup 141 — групповые не отданы в Windows (вопрос ревьюеру).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


===== HANDOFF до отчёта 0.7.0.56 (13.12.2026) =====
﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-6 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–54 (M6 шаг 5b, M7-1…M7-4: отключение, PN в REO) — в архиве.
- **0.7.0.55 / oem81.inf — M7-5 пройден** ([пакет](build/package-0.7.0.55.txt), [отчёт](build/mhi-0.7.0.55-m7-5.md)): ADDBA TID 0 принят,
  Response ACK; точка больше не шлёт ADDBA/DELBA; ping 300/300, 2–41 мс, 5 GTK.
- **0.7.0.56 — M7-6 (D5b R1) собран, не прогонялся** ([пакет](build/package-0.7.0.56.txt), [план](build/run-plan-0.7.0.56.md)): после M7Disconnect —
  WLAN_MODE OFF ≤ 1 с → quiescing → force wake → STOP 20, 21 (≤ 5 с) → event rings → 10 с тишины; порядок — `d5b_r1.c`, тест `r1`.
- **DMA удержан с 11:40 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–81. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 55 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…5 — 0.7.0.51–55: REO, отключение, PN в REO, приём ADDBA.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping ~110 мс и пики при ADDBA/DELBA — решено в M7-5 (0.7.0.55: макс. 41 мс). GroupUp 0 — не потеря: все group-кадры 0.7.0.55 — эхо (разбор в отчёте 0.7.0.55, notes/dp-rx.md).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист; R1 — 0.7.0.56).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


---
## HANDOFF до сборки 0.7.0.57 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-6 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–54 (M6 шаг 5b, M7-1…M7-4: отключение, PN в REO) — в архиве.
- **0.7.0.55 / oem81.inf — M7-5 пройден** ([пакет](build/package-0.7.0.55.txt), [отчёт](build/mhi-0.7.0.55-m7-5.md)): ADDBA TID 0 принят,
  Response ACK; точка больше не шлёт ADDBA/DELBA; ping 300/300, 2–41 мс, 5 GTK.
- **0.7.0.56 / oem82.inf — M7-6 (D5b R1) пройден** ([пакет](build/package-0.7.0.56.txt), [отчёт](build/mhi-0.7.0.56-m7-6.md)): QMI OFF ответ 34 мс,
  STOP 20/21 код 1 по 16 мс, контексты → 0x4, SYSERR 0 за 5 с, тишина 10 с без изменений; ping 300/300, 5 GTK.
- **DMA удержан с 12:29 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–81; при следующей сборке добавить 82. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 55–56 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…5 — 0.7.0.51–55: REO, отключение, PN в REO, приём ADDBA.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Ping ~110 мс и пики при ADDBA/DELBA — решено в M7-5 (0.7.0.55: макс. 41 мс). GroupUp 0 — не потеря: все group-кадры 0.7.0.55 — эхо (разбор в отчёте 0.7.0.55, notes/dp-rx.md).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист; R1 — 0.7.0.56).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


---
## HANDOFF до сборки 0.7.0.58 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-7 собран, ждёт подтверждения)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–55 (M6 шаг 5b, M7-1…M7-5) — в архиве.
- **0.7.0.56 / oem82.inf — M7-6 (D5b R1) пройден** ([пакет](build/package-0.7.0.56.txt), [отчёт](build/mhi-0.7.0.56-m7-6.md)): QMI OFF ответ 34 мс,
  STOP 20/21 код 1 по 16 мс, контексты → 0x4, SYSERR 0 за 5 с, тишина 10 с без изменений; ping 300/300, 5 GTK.
- **0.7.0.57 — M7-7 (D5b R2) собран, не испытан** ([пакет](build/package-0.7.0.57.txt), [план](build/run-plan-0.7.0.57.md)): M3 после R1 (MHICTRL 15:8 = 5,
  MHISTATUS M3 ≤ 1 с), тишина в ping и после M3, пакеты канала 21. Ждёт подтверждения.
- **DMA удержан с 12:29 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–82; при следующей сборке добавить oem 0.7.0.57. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 56 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…5 — 0.7.0.51–55: REO, отключение, PN в REO, приём ADDBA.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо (notes/dp-rx.md).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R0 в каждом прогоне чист; R1 — 0.7.0.56, R2 (M3) — 0.7.0.57).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO тестов — `WCN_ISO` (12.12 — G:).


---
## HANDOFF до прогона 0.7.0.58 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-7 / 0.7.0.58 собран, ждёт подтверждения)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–55 (M6 шаг 5b, M7-1…M7-5) — в архиве.
- **0.7.0.56 / oem82.inf — M7-6 (D5b R1) пройден** ([пакет](build/package-0.7.0.56.txt), [отчёт](build/mhi-0.7.0.56-m7-6.md)): QMI OFF ответ 34 мс,
  STOP 20/21 код 1 по 16 мс, контексты → 0x4, SYSERR 0 за 5 с, тишина 10 с без изменений; ping 300/300, 5 GTK.
- **0.7.0.58 — M7-7 (D5b R2) собран, не испытан** ([пакет](build/package-0.7.0.58.txt), [план](build/run-plan-0.7.0.58.md)): M3 после R1; после M3
  ни одной записи MMIO/doorbell (затвор, M7R2Gate); тишина в ping и после M3. 0.7.0.57 не ставился — в архиве.
- **DMA удержан с 12:29 13.12: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–82; при следующей сборке добавить oem 0.7.0.58. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 56 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до сборки 0.7.0.59 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-7 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–55 (M6 шаг 5b, M7-1…M7-5) — в архиве.
- **0.7.0.56 / oem82.inf — M7-6 (D5b R1) пройден** ([пакет](build/package-0.7.0.56.txt), [отчёт](build/mhi-0.7.0.56-m7-6.md)): QMI OFF ответ 34 мс,
  STOP 20/21 код 1 по 16 мс, контексты → 0x4, SYSERR 0 за 5 с, тишина 10 с без изменений; ping 300/300, 5 GTK.
- **0.7.0.58 / oem83.inf — M7-7 (D5b R2) пройден** ([пакет](build/package-0.7.0.58.txt), [отчёт](build/mhi-0.7.0.58-m7-7.md)): M3 за 16 мс, SYSERR 0, EE 2;
  после M3 записей 0 (Halt не вызывался), тишина 10 с без изменений, в ping суммы меняются; ping 300/300, 6 GTK.
- **DMA удержан с 13:28 13.12, чип в M3: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–82; при следующей сборке добавить 83. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 56 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип в M0 до обесточивания: нет гашения при выключении Windows.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до прогона 0.7.0.59 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-8 / 0.7.0.59 собран, ждёт подтверждения)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- **0.7.0.58 / oem83.inf — M7-7 (D5b R2) пройден** ([пакет](build/package-0.7.0.58.txt), [отчёт](build/mhi-0.7.0.58-m7-7.md)): M3 за 16 мс, SYSERR 0, EE 2;
  после M3 записей 0 (Halt не вызывался), тишина 10 с без изменений, в ping суммы меняются; ping 300/300, 6 GTK.
- **0.7.0.59 — M7-8 (D5b R3) собран, не испытан** ([пакет](build/package-0.7.0.59.txt), [план](build/run-plan-0.7.0.59.md)): после R2 MHICTRL = 0x2
  (целиком, как qwz), бит RESET ≤ 24 мс, BHI INTVEC = 0; затвор пропускает ровно эти 2 записи. Ждёт подтверждения.
- **DMA удержан с 13:28 13.12, чип в M3: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–83; при следующей сборке добавить 84. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 58 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.59).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до сборки 0.7.0.60 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-8: стоп R3, вопрос ревьюеру)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- **0.7.0.58 / oem83.inf — M7-7 (D5b R2) пройден** ([пакет](build/package-0.7.0.58.txt), [отчёт](build/mhi-0.7.0.58-m7-7.md)): M3 за 16 мс, SYSERR 0, EE 2;
  после M3 записей 0 (Halt не вызывался), тишина 10 с без изменений, в ping суммы меняются; ping 300/300, 6 GTK.
- **0.7.0.59 / oem84.inf — M7-8 (R3) стоп** ([отчёт](build/mhi-0.7.0.59-m7-8.md)): BHI INTVEC в M3 = 0xFFFFFFFF на первом чтении,
  записей R3 0; R1, R2 (M3 28 мс), ping 300/300 — как прежде. Вопрос ревьюеру: читать ли INTVEC до RESET.
- **DMA удержан с 14:05 13.12, чип в M3: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–83; при следующей сборке добавить 84 (0.7.0.59). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 58 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.59).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до прогона 0.7.0.60 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-8: 0.7.0.60 собран, ждёт подтверждения)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- 0.7.0.58 / oem83 — M7-7 (R2, M3 за 16 мс, затвор, 0 записей после M3) пройден; отчёт в архиве.
- **0.7.0.59 / oem84.inf — M7-8 (R3) стоп** ([отчёт](build/mhi-0.7.0.59-m7-8.md)): BHI INTVEC в M3 = 0xFFFFFFFF на первом чтении,
  записей R3 0; R1, R2 (M3 28 мс), ping 300/300 — как прежде. Решение ревьюера: INTVEC FFFFFFFF — не стоп.
- **0.7.0.60 — R3 с этим правилом, собран, не испытан** ([пакет](build/package-0.7.0.60.txt), [план](build/run-plan-0.7.0.60.md)). Ждёт подтверждения.
- **DMA удержан с 14:05 13.12, чип в M3: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–84; при следующей сборке добавить 85. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 59 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.59).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до WARM-1 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-8 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- 0.7.0.58 / oem83 — M7-7 (R2, M3 за 16 мс, затвор, 0 записей после M3) пройден; отчёт в архиве.
- 0.7.0.59 / oem84 — стоп R3: INTVEC в M3 = FFFFFFFF, записей 0 ([отчёт](build/mhi-0.7.0.59-m7-8.md)); ревьюер: не стоп.
- **0.7.0.60 / oem85.inf — M7-8 (D5b R3) пройден** ([пакет](build/package-0.7.0.60.txt), [отчёт](build/mhi-0.7.0.60-m7-8.md)): RESET снят за 15 мс, MHICTRL 0,
  MHISTATUS 0x101, INTVEC 0, SYSERR 0; BlockedAfterM3 0, AllowedR3 2; тишина 10 с без изменений; ping 300/300.
- **DMA удержан с 16:04 13.12, чип после MHI RESET: перед любым прогоном обесточить ПК.** Маркер на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–84; при следующей сборке добавить 85 (0.7.0.60). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 59 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до отчёта WARM-1 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (WARM-1: ждёт тёплой перезагрузки)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- 0.7.0.58 / oem83 — M7-7 (R2, M3 за 16 мс, затвор, 0 записей после M3) пройден; отчёт в архиве.
- 0.7.0.59 / oem84 — стоп R3: INTVEC в M3 = FFFFFFFF, записей 0 ([отчёт](build/mhi-0.7.0.59-m7-8.md)); ревьюер: не стоп.
- **0.7.0.60 / oem85.inf — M7-8 (D5b R3) пройден** ([пакет](build/package-0.7.0.60.txt), [отчёт](build/mhi-0.7.0.60-m7-8.md)): RESET снят за 15 мс, MHICTRL 0,
  MHISTATUS 0x101, INTVEC 0, SYSERR 0; BlockedAfterM3 0, AllowedR3 2; тишина 10 с без изменений; ping 300/300.
- **DMA удержан с 16:04 13.12, чип после RESET: WARM-1, затем обесточить.** Маркер есть.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–84; при следующей сборке добавить 85 (0.7.0.60). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 59 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до холодной проверки WARM-1 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (WARM-1: стоп, карты нет)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- 0.7.0.58 / oem83 — M7-7 (R2, M3 за 16 мс, затвор, 0 записей после M3) пройден; отчёт в архиве.
- 0.7.0.59 / oem84 — стоп R3: INTVEC в M3 = FFFFFFFF, записей 0 ([отчёт](build/mhi-0.7.0.59-m7-8.md)); ревьюер: не стоп.
- **0.7.0.60 / oem85.inf — M7-8 (D5b R3) пройден** ([пакет](build/package-0.7.0.60.txt), [отчёт](build/mhi-0.7.0.60-m7-8.md)): RESET снят за 15 мс, MHICTRL 0,
  MHISTATUS 0x101, INTVEC 0, SYSERR 0; BlockedAfterM3 0, AllowedR3 2; тишина 10 с без изменений; ping 300/300.
- **WARM-1 стоп** ([отчёт](build/warm-1.md)): после тёплой перезагрузки карты и её порта нет; WHEA/BugCheck 0. **Обесточить.**
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–84; при следующей сборке добавить 85 (0.7.0.60). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 59 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до WARM-0 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (WARM-1 стоп)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–56 (M6 шаг 5b, M7-1…M7-6) — в архиве.
- 0.7.0.58 / oem83 — M7-7 (R2, M3 за 16 мс, затвор, 0 записей после M3) пройден; отчёт в архиве.
- 0.7.0.59 / oem84 — стоп R3: INTVEC в M3 = FFFFFFFF, записей 0 ([отчёт](build/mhi-0.7.0.59-m7-8.md)); ревьюер: не стоп.
- **0.7.0.60 / oem85.inf — M7-8 (D5b R3) пройден** ([пакет](build/package-0.7.0.60.txt), [отчёт](build/mhi-0.7.0.60-m7-8.md)): RESET снят за 15 мс, MHICTRL 0,
  MHISTATUS 0x101, INTVEC 0, SYSERR 0; BlockedAfterM3 0, AllowedR3 2; тишина 10 с без изменений; ping 300/300.
- **WARM-1 стоп** ([отчёт](build/warm-1.md)): тёплая — карты и порта нет; холодная — есть, код 10; WHEA 0.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–84; при следующей сборке добавить 85 (0.7.0.60). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 59 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до сборки 0.7.0.61 (13.12)

﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (WARM-0 пройден)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–58 (M6 шаг 5b, M7-1…M7-7: R1, R2 + затвор) — в архиве.
- 0.7.0.59 / oem84 — стоп R3: INTVEC в M3 = FFFFFFFF, записей 0 ([отчёт](build/mhi-0.7.0.59-m7-8.md)); ревьюер: не стоп.
- **0.7.0.60 / oem85.inf — M7-8 (D5b R3) пройден** ([пакет](build/package-0.7.0.60.txt), [отчёт](build/mhi-0.7.0.60-m7-8.md)): RESET снят за 15 мс, MHICTRL 0,
  MHISTATUS 0x101, INTVEC 0, SYSERR 0; BlockedAfterM3 0, AllowedR3 2; тишина 10 с без изменений; ping 300/300.
- **WARM-1 стоп** ([отчёт](build/warm-1.md)): тёплая — карты и порта нет; холодная — есть, код 10; WHEA 0.
- WARM-0 ([отчёт](build/warm-0.md)): тёплая без запуска чипа — карта есть, код 10.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–84; при следующей сборке добавить 85 (0.7.0.60). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 59 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Пики ping при ADDBA — решено в M7-5. GroupUp 0 — не потеря, только эхо ([задание A](build/groupup-0.7.0.54-55.md)).
2. Deauth при завершении — решено в M7-3 (0.7.0.53).
3. После прогона чип не гасится Windows: обесточивание вручную.
4. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание > 1 с (в коде 3 с).
5. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
6. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
7. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (SoC reset) не повторять; протокол D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до прогона 0.7.0.61 (13.12)

﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (0.7.0.61 / M7-9 собран, ждёт прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–59 (M6 шаг 5b, M7-1…M7-8: R1, R2 + затвор; 59 — стоп R3 на INTVEC FFFFFFFF) — в архиве.
- **0.7.0.61 — M7-9 (D5b R4) собран, не испытан** ([пакет](build/package-0.7.0.61.txt), [сверка и ответы](build/m7-9-check.md)):
  вектора BHIe, WLAON, импульс 0x3008, RESET при SYSERR, PBL ≤ 1 с; 8 (10) записей. Ждёт подтверждения, `-Stage m7-9`; затем WARM-2.
- **0.7.0.60 / oem85.inf — M7-8 (D5b R3) пройден** ([пакет](build/package-0.7.0.60.txt), [отчёт](build/mhi-0.7.0.60-m7-8.md)): RESET снят за 15 мс, MHICTRL 0,
  MHISTATUS 0x101, INTVEC 0, SYSERR 0; BlockedAfterM3 0, AllowedR3 2; тишина 10 с без изменений; ping 300/300.
- **WARM-1 стоп** ([отчёт](build/warm-1.md)): тёплая — карты и порта нет; холодная — есть, код 10; WHEA 0.
- WARM-0 ([отчёт](build/warm-0.md)): тёплая без запуска чипа — карта есть, код 10.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–85. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 60 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Чип после прогона не гасится: обесточивание вручную.
2. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание 3 с.
3. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
4. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
5. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60, R4 — 0.7.0.61).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до сборки 0.7.0.62 (13.12.2026)

﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-9 и WARM-2 пройдены, ждёт обесточивания)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–59 (M6 шаг 5b, M7-1…M7-8: R1, R2 + затвор; 59 — стоп R3 на INTVEC FFFFFFFF) — в архиве.
- **0.7.0.61 / oem86.inf — M7-9 (D5b R4) пройден** ([пакет](build/package-0.7.0.61.txt), [отчёт](build/mhi-0.7.0.61-m7-9.md), [сверка](build/m7-9-check.md)):
  после импульса SYSERR 0xFF04 → RESET 23 мс; PBL с 1-го опроса (EE 0, регистры = эталон gate); 10 записей; тишина 10 с.
  WARM_SW_ENTRY := 0 не удержался. ping 300/300.
- 0.7.0.60 / oem85 — M7-8 (R3) пройден ([отчёт](build/mhi-0.7.0.60-m7-8.md)).
- **WARM-2 пройден** ([отчёт](build/warm-2.md)): тёплая после R1–R4 — карта и порт на месте, код 10, WHEA 0. WARM-1 (после R1–R3) —
  карта пропала ([отчёт](build/warm-1.md)); WARM-0 (без запуска) — на месте ([отчёт](build/warm-0.md)).
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–85; при следующей сборке добавить 86 (0.7.0.61). Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 60–61 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Чип после прогона не гасится Windows: обесточивание вручную.
2. Кредит WMI 1/2 в конце серии (0.7.0.34–35), ожидание 3 с.
3. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
4. Не проверено: порядок байтов RSC (всегда 0), нагрузка, крупные пакеты, связь > 330 с.
5. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, с 0.7.0.55 UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом, [проект](build/notes/reo-cmd.md). События Reo*/BaAction/BaSession/M7* — из XML.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 0.7.0.56, R2 — 0.7.0.58, R3 — 0.7.0.60, R4 — 0.7.0.61).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`. Смена PTK — в M7.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` 13.12 11:04: точка восстановлена (`~/save/restore.sh`), Check MATCHES, 44/HT40.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1` в своём окне.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
## HANDOFF до прогона 0.7.0.62 (13.12.2026)

﻿# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-10: 0.7.0.62 собран, ждёт подтверждения прогона)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–60 (M6 шаг 5b, M7-1…M7-8: R1, R2 + затвор, R3) — в архиве.
- **0.7.0.61 / oem86.inf — M7-9 (D5b R4) пройден** ([пакет](build/package-0.7.0.61.txt), [отчёт](build/mhi-0.7.0.61-m7-9.md), [сверка](build/m7-9-check.md)):
  SYSERR после импульса → RESET 23 мс, PBL сразу (= эталон gate), 10 записей; WARM_SW_ENTRY := 0 не держится.
- **0.7.0.62 — M7-10 собран, не испытан** ([пакет](build/package-0.7.0.62.txt), [сверка и решения](build/m7-10-check.md), [план](build/run-plan-0.7.0.62.md)):
  окно кончается M7Disconnect, поток ждёт; ShutdownEx(PowerOff)/Halt → WcnStopChip (R1–R4, ≤ 30 с) → реестр `M7Stop`.
- **WARM-2 пройден** ([отчёт](build/warm-2.md)): тёплая после R1–R4 — карта на месте. WARM-1 (после R1–R3) —
  карта пропала ([отчёт](build/warm-1.md)); WARM-0 (без запуска) — на месте ([отчёт](build/warm-0.md)).
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–86; 0.7.0.62 — добавить после прогона. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 61 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Гашение чипа при выключении Windows — 0.7.0.62 (M7-10), не испытано; пока обесточивание вручную.
2. Кредит WMI 1/2 в конце серии (0.7.0.34–35).
3. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
4. Не проверено: порядок байтов RSC, нагрузка, крупные пакеты, связь > 330 с.
5. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом ([проект](build/notes/reo-cmd.md)).
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart`; точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.

## HANDOFF до сборки 0.7.0.63 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-10 прогон: карта на месте, M7Stop не записан; ждёт ревью и обесточивания)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–60 (M6 шаг 5b, M7-1…M7-8: R1, R2 + затвор, R3) — в архиве.
- **0.7.0.61 / oem86.inf — M7-9 (D5b R4) пройден** ([пакет](build/package-0.7.0.61.txt), [отчёт](build/mhi-0.7.0.61-m7-9.md), [сверка](build/m7-9-check.md)):
  SYSERR после импульса → RESET 23 мс, PBL сразу (= эталон gate), 10 записей; WARM_SW_ENTRY := 0 не держится.
- **0.7.0.62 / oem87 — M7-10**: WARM-3 карта на месте, код 10, WHEA 0; M7Stop нет ([отчёт](build/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md), [пакет](build/package-0.7.0.62.txt), [сверка](build/m7-10-check.md)):
  окно → M7Disconnect → M7Park; ShutdownEx → WcnStopChip (R1–R4) → реестр `M7Stop`.
- **WARM-2 пройден** ([отчёт](build/warm-2.md)): тёплая после R1–R4 — карта на месте. WARM-1 (после R1–R3) —
  карта пропала ([отчёт](build/warm-1.md)); WARM-0 (без запуска) — на месте ([отчёт](build/warm-0.md)).
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–86; 87 — по решению ревьюера. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 61 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33: QMI/WLFW, OEM-прошивка, CE/HTC/WMI (MAC XX:XX:XX:XX:XX:XX), кольца DP, скан.
- M5 — 0.7.0.34–43: VDEV/PEER, AUTH/ASSOC, RX/TX, DHCP, ping. M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.
- M6 — 0.7.0.44–50: RSN, 4-way, PTK+GTK, ping по WPA2, PN без ложных отбросов, 5 смен GTK.

## Открытые вопросы
1. Гашение при выключении: ShutdownEx в ETW не виден ([отчёт](build/mhi-0.7.0.62-m7-10b.md)), вопрос ревьюеру.
2. Кредит WMI 1/2 в конце серии.
3. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
4. Не проверено: порядок байтов RSC, нагрузка, крупные пакеты, связь > 330 с.
5. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом ([проект](build/notes/reo-cmd.md)).
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`, 12.12 ок); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart`; точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.

## HANDOFF после WARM-4 (13.12.2026)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (WARM-4 на 0.7.0.63: карта пропала → M7-10 засчитан)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–61 (M6 шаг 5b, M7-1…M7-9: R1, R2 + затвор, R3, R4) — в архиве; M7-9 пройден ([сверка](build/m7-9-check.md)).
- **0.7.0.62 / oem87 — M7-10**: WARM-3 карта на месте, код 10, WHEA 0; M7Stop нет ([отчёт](build/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md), [пакет](build/package-0.7.0.62.txt), [сверка](build/m7-10-check.md)):
  окно → M7Disconnect → M7Park; ShutdownEx → WcnStopChip (R1–R4) → реестр `M7Stop`.
  M7-10b (AutoLogger): ShutdownEx до закрытия ETW не виден ([отчёт](build/mhi-0.7.0.62-m7-10b.md)).
- **0.7.0.63 / oem88 — WARM-4** ([пакет](build/package-0.7.0.63.txt), [дифф](build/diff-0.7.0.62-63.patch)):
  `Parameters\StopOnShutdown` (нет → 1); 0 — ShutdownEx только флаги (как 0.53), 1 — как 0.62. ETW M7StopParam.
  Вопрос ревьюеру в пакете: при 0 рабочий после Shutdown снимает wake doorbell (2 записи, как 0.53 в конце окна).
- WARM-4 шаг 0 ([сверка](build/warm-4-check.md)): 0.53 в ShutdownEx/Halt в карту не пишет.
- WARM-2 (после R1–R4) — карта на месте ([отчёт](build/warm-2.md)); WARM-1 (R1–R3) — пропала; WARM-0 — на месте.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–87. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 62 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33 (QMI/WLFW, CE/HTC/WMI, DP, скан); M5 — 34–43 (связь, DHCP, ping); M6 — 44–50 (WPA2, rekey).
- M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.

## Открытые вопросы
1. WARM-4 (0.7.0.63 / oem88, StopOnShutdown = 0): карта пропала ([отчёт](build/warm-4.md)) → M7-10 засчитан; ждёт ревьюера.
2. Кредит WMI 1/2 в конце серии.
3. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
4. Не проверено: порядок байтов RSC, нагрузка, крупные пакеты, связь > 330 с.
5. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом ([проект](build/notes/reo-cmd.md)).
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart`; точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---

## HANDOFF до H1 (заменён 13.12.2026 при сборке 0.7.0.64)

# HANDOFF — WCN7850/NCM865, 13.12.2026 (M7-10 засчитан по WARM-4; железо на паузе до ревизии)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–61 (M6 шаг 5b, M7-1…M7-9: R1, R2 + затвор, R3, R4) — в архиве; M7-9 пройден ([сверка](build/m7-9-check.md)).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–88. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md`: 62 в `build/`, раньше — в архиве)
- M1–M4 — 0.7.0.16–33 (QMI/WLFW, CE/HTC/WMI, DP, скан); M5 — 34–43 (связь, DHCP, ping); M6 — 44–50 (WPA2, rekey).
- M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.

## Открытые вопросы
1. Кредит WMI 1/2 в конце серии.
2. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
3. Не проверено: порядок байтов RSC, нагрузка, крупные пакеты, связь > 330 с.
4. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом ([проект](build/notes/reo-cmd.md)).
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check — по ключу, BatchMode; не испытан); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.

---

# HANDOFF — WCN7850/NCM865, 13.12.2026 (H1: 0.7.0.64 испытан, стоп Tail)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- 0.7.0.50–62 (M6 шаг 5b, M7-1…M7-10: R1, R2 + затвор, R3, R4, выключение) — в архиве; M7-9 пройден ([сверка](build/m7-9-check.md)).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/archive/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/archive/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- REV-0 принят ([разбор](build/review-codex/triage.md)). **H1 0.7.0.64 / oem89** — [отчёт](build/mhi-0.7.0.64-h1.md), ping 300/300, GTK 6/6, PN 0 отбросов. Стоп Tail (пароль), без повтора. Ждём обесточивания и ревью.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–88. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md` до 62 — в архиве; 63 — `build/warm-4.md`)
- M1–M4 — 0.7.0.16–33 (QMI/WLFW, CE/HTC/WMI, DP, скан); M5 — 34–43 (связь, DHCP, ping); M6 — 44–50 (WPA2, rekey).
- M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.

## Открытые вопросы
1. Кредит WMI 1/2 в конце серии.
2. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
3. Не проверено на железе: отказы PN, нагрузка, крупные пакеты, связь > 330 с.
4. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO: `M7ReoBatch` (UpdatePn, QueueStats, UpdateBa — `M7BaService`); `reo_regs.h` — только скриптом ([проект](build/notes/reo-cmd.md)).
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check — BatchMode OK, Tail требует пароль); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---

# HANDOFF — WCN7850/NCM865, 13.12.2026 (H2: 0.7.0.65 / oem90)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.63 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/archive/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/archive/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/archive/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- **H1 принят**, 0.7.0.64 / oem89 — [отчёт](build/mhi-0.7.0.64-h1.md), ping 300/300, GTK 6/6, PN 0, AP подтвердил deauth 3.
- **H2 0.7.0.65** по [REV-0](build/review-codex/triage.md), [пакет](build/package-0.7.0.65.txt), [дифф](build/diff-0.7.0.64-65.patch), [план](build/run-plan-0.7.0.65.md). Один запуск разрешён и выполнен, oem90. [Отчёт H2](build/mhi-0.7.0.65-h2.md). Не повторять.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–89. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md` до 62 — в архиве; 63 — `build/warm-4.md`)
- M1–M4 — 0.7.0.16–33 (QMI/WLFW, CE/HTC/WMI, DP, скан); M5 — 34–43 (связь, DHCP, ping); M6 — 44–50 (WPA2, rekey).
- M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.

## Открытые вопросы
1. Кредит WMI 1/2 в конце серии.
2. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
3. Не проверено на железе: отказы PN, нагрузка, крупные пакеты, связь > 330 с.
4. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail — BatchMode, Tail проверен mock); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---

# HANDOFF — WCN7850/NCM865, 13.12.2026 (H2: 0.7.0.65 / oem90)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.63 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/archive/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/archive/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/archive/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- **H1 принят**, 0.7.0.64 / oem89 — [отчёт](build/mhi-0.7.0.64-h1.md), ping 300/300, GTK 6/6, PN 0, AP подтвердил deauth 3.
- **H2 0.7.0.65** по [REV-0](build/review-codex/triage.md), [пакет](build/package-0.7.0.65.txt), [дифф](build/diff-0.7.0.64-65.patch), [план](build/run-plan-0.7.0.65.md). [Отчёт H2](build/mhi-0.7.0.65-h2.md) для ревью. Ping 300/300, GTK 6/6, WARM-3 пройден, карта код 10, порт OK. Обесточивает владелец, без повтора.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–89. Откат до M6 — 0.7.0.43 / oem69.

## Пройдено (отчёты `mhi-<версия>-*.md` до 62 — в архиве; 63 — `build/warm-4.md`)
- M1–M4 — 0.7.0.16–33 (QMI/WLFW, CE/HTC/WMI, DP, скан); M5 — 34–43 (связь, DHCP, ping); M6 — 44–50 (WPA2, rekey).
- M7-1…6 — 0.7.0.51–56: REO, отключение, PN, ADDBA, R1.

## Открытые вопросы
1. Кредит WMI 1/2 в конце серии.
2. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
3. Не проверено на железе: отказы PN, нагрузка, крупные пакеты, связь > 330 с.
4. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail по ключу проверены на H2); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- **Прогон:** `run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount ≤300]`; повтор — новый `-Stage`; пакет в хранилище — `-SkipInstall -PublishedInf oemNN.inf`.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
# HANDOFF — WCN7850/NCM865, 14.12.2026 (M7-11, 0.7.0.66)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.64 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/archive/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/archive/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/archive/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- **H1 принят**, 0.7.0.64 / oem89 — [отчёт](build/archive/mhi-0.7.0.64-h1.md), ping 300/300, GTK 6/6, PN 0, AP подтвердил deauth 3.
- [H2 0.7.0.65 / oem90](build/mhi-0.7.0.65-h2.md) — ping 300/300, GTK 6/6, WARM-3 пройден, карта код 10, порт OK.
- **M7-11 0.7.0.66** собран и подписан, без установки. Одобрены [пакет](build/package-0.7.0.66.txt), [дифф](build/diff-0.7.0.65-66.patch), [план](build/run-plan-0.7.0.66.md).
- [Дополнение к скрипту](build/diff-0.7.0.66-load.patch) — метки ping, отказ SSH. Уточнения в плане.
- После обесточивания и холодного старта владелец явно разрешает один прогон и /tmp/wcn-load.bin на точке. Нагрузка через «Ethernet 4» к 192.0.2.74. Затем обесточивание без WARM.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–90. Откат до M6 — 0.7.0.43 / oem69.

## Открытые вопросы
1. Кредит WMI 1/2 в конце серии.
2. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
3. Не проверено на железе: отказы PN, нагрузка, крупные пакеты, связь > 330 с.
4. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail по ключу проверены на H2); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- Один прогон на цикл питания. Маркер снимает только run-m3b.ps1 внутри разрешённого прогона.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.

---
# HANDOFF — WCN7850/NCM865, 14.12.2026 (M7-11, 0.7.0.66)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.64 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/archive/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/archive/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/archive/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- **H1 принят**, 0.7.0.64 / oem89 — [отчёт](build/archive/mhi-0.7.0.64-h1.md), ping 300/300, GTK 6/6, PN 0, AP подтвердил deauth 3.
- [H2 0.7.0.65 / oem90](build/mhi-0.7.0.65-h2.md) — ping 300/300, GTK 6/6, WARM-3 пройден, карта код 10, порт OK.
- **M7-11 0.7.0.66** установлен, стоп WLFW 0xC000009A, DMA удержана. [План](build/run-plan-0.7.0.66.md).
- [Дополнение к скрипту](build/diff-0.7.0.66-load.patch) — метки ping, отказ SSH. Уточнения в плане.
- После обесточивания сразу при загрузке владелец запускает тот же пакет с -Stage m7-11b. Проверить OEM и согласовать -SkipInstall. Без WARM.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–90. Откат до M6 — 0.7.0.43 / oem69.

## Открытые вопросы
- WLFW mem_req 7 МБ + выравнивание → 15,4 МБ ниже 4 ГБ; при фрагментации старт невозможен. [QMI](build/notes/boot-qmi.md)
1. Кредит WMI 1/2 в конце серии.
2. Перезагрузка 11.12 15:24 — причина не установлена ([отчёт](build/archive/reboot-2026-12-11.md)).
3. Не проверено на железе: отказы PN, нагрузка, крупные пакеты, связь > 330 с.
4. Сверка 19–20 ([таблица](build/peers-check-19-20.md)): offset 400, банк TX ([патч](build/patch-bank-0x4A32.patch) не применён), encrypt_type.

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail по ключу проверены на H2); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- Один прогон на цикл питания. Маркер снимает только run-m3b.ps1 внутри разрешённого прогона.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.

---

# HANDOFF — WCN7850/NCM865, 14.12.2026 (M7 закрыт, 0.7.0.66)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.64 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 п.9 закрыт — M7-10 засчитан** (ревьюер 13.12, контраст StopOnShutdown 0/1): 0.7.0.62 / oem87 — WARM-3 карта
  на месте ([отчёт](build/archive/mhi-0.7.0.62-m7-10.md), [WARM-3](build/warm-3.md)); 0.7.0.63 / oem88, StopOnShutdown = 0 —
  WARM-4 карта пропала ([отчёт](build/warm-4.md), [пакет](build/archive/package-0.7.0.63.txt)). Таблица WARM-0…4 — [mhi.md](build/notes/mhi.md).
- **ShutdownEx вызывается после закрытия ETW и реестра** ([M7-10b](build/archive/mhi-0.7.0.62-m7-10b.md)): запись M7Stop
  в реестр при Shutdown бесполезна (для Halt остаётся); итог гашения при выключении — по наличию карты.
- **H1 принят**, 0.7.0.64 / oem89 — [отчёт](build/archive/mhi-0.7.0.64-h1.md), ping 300/300, GTK 6/6, PN 0, AP подтвердил deauth 3.
- [H2 0.7.0.65 / oem90](build/mhi-0.7.0.65-h2.md) — ping 300/300, GTK 6/6, WARM-3 пройден, карта код 10, порт OK.
- **M7 закрыт, п.1–10.** [M7-11b](build/mhi-0.7.0.66-m7-11b.md), 0.7.0.66 / oem91.inf. Окно 2100 с, GTK 35/35, ping 300/300, 300/300 и 299/300, SHA-256 4/4, ETW Lost 0, отключение Done. После прогона обесточивание владельцем, без WARM.
- `$Protected` (`run-m3b.ps1`): oem47, 49, 50, 53, 58–63, 65–90. Откат до M6 — 0.7.0.43 / oem69.

## Открытые вопросы
1. TX — 24164 отказа NBL из-за исчерпания 64 слотов, TxBad=0. Анализ и предложение в отчёте M7-11b.
2. WLFW mem fallback. WLFW mem_req 7 МБ + выравнивание → 15,4 МБ ниже 4 ГБ; при фрагментации старт невозможен. Первый M7-11 остановлен на 0xC000009A. [QMI](build/notes/boot-qmi.md).
3. Ping 110 мс на телефоне. В M7-11b с Ubuntu максимум 32 мс, один локальный отказ «Нет ресурсов».

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail по ключу проверены на H2); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- Один прогон на цикл питания. Маркер снимает только run-m3b.ps1 внутри разрешённого прогона.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


---
# HANDOFF — WCN7850/NCM865, 14.12.2026 (M8-1, 0.7.0.67)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.65 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 закрыт, п.1–10.** [M7-11b](build/mhi-0.7.0.66-m7-11b.md), 0.7.0.66 / oem91.inf установлен. Окно 2100 с, GTK 35/35, ping 300/300, 300/300 и 299/300, SHA-256 4/4, ETW Lost 0, отключение Done.
- M7-10 засчитан по WARM-3/4, StopOnShutdown=1/0. ShutdownEx после закрытия ETW и реестра, итог по наличию карты. [Таблица](build/notes/mhi.md). [H1](build/archive/mhi-0.7.0.64-h1.md) и [H2](build/archive/mhi-0.7.0.65-h2.md) пройдены.
- **M8-1 0.7.0.67** собран, подписан, не установлен. [Пакет](build/package-0.7.0.67.txt), [дифф от M7-11b](build/diff-0.7.0.66-67.patch), [расчёт](build/m8-1-plan.md), [план](build/run-plan-0.7.0.67.md). Пул 511, резерв 4, FIFO 1024 NBL. Mock прошли. oem91.inf защищён.
- Пакет и план M8-1 одобрены. После подтверждения владельцем обесточивания, холодного старта без ВМ и временного файла на AP — предусловия только чтением. Команду запускает владелец, без опросов до «готово». Без WARM.

## Открытые вопросы
1. TX — в M7-11b было 24164 отказа NBL из-за исчерпания 64 слотов. M8-1 требует 0 отбросов и пустую FIFO в Final. Вверх ≥0,8 × вниз — цель. При недоборе с нулевыми отбросами дать гипотезу по TxQueueMax, TxQueueWaitMaxMs и TclMax, без кода.
2. WLFW mem fallback. WLFW mem_req 7 МБ + выравнивание → 15,4 МБ ниже 4 ГБ; при фрагментации старт невозможен. Первый M7-11 остановлен на 0xC000009A. [QMI](build/notes/boot-qmi.md).
3. Ping 110 мс на телефоне. В M7-11b с Ubuntu максимум 32 мс, один локальный отказ «Нет ресурсов».

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail по ключу проверены на H2); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- Один прогон на цикл питания. Маркер снимает только run-m3b.ps1 внутри разрешённого прогона.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.


# HANDOFF — WCN7850/NCM865, 14.12.2026 (M8-1, 0.7.0.67)

Windows 10 19044, PCI 17CB:1107 / 105B:E0F7. Правила — [CLAUDE.md](CLAUDE.md), справка — [notes](build/notes/INDEX.md),
архив — [build/archive/INDEX.md](build/archive/INDEX.md), прежние HANDOFF — `build/archive/HANDOFF-history.md`.

## База
- До 0.7.0.65 включительно — архив. [Сверка M7-9](build/m7-9-check.md).
- **M7 закрыт, п.1–10.** [M7-11b](build/mhi-0.7.0.66-m7-11b.md), 0.7.0.66 / oem91.inf ранее. Окно 2100 с, GTK 35/35, ping 300/300, 300/300 и 299/300, SHA-256 4/4, ETW Lost 0, отключение Done.
- M7-10 засчитан по WARM-3/4, StopOnShutdown=1/0. ShutdownEx после закрытия ETW и реестра, итог по наличию карты. [Таблица](build/notes/mhi.md). [H1](build/archive/mhi-0.7.0.64-h1.md) и [H2](build/archive/mhi-0.7.0.65-h2.md) пройдены.
- **M8-1 0.7.0.67 / oem92.inf установлен**. [Отчёт](build/mhi-0.7.0.67-m8-1.md) на ревью, обязательные критерии выполнены. TX отброшено 0, FIFO максимум 615, ожидание 79 мс, TCL 507. Ping 900/900, хеши 4/4, GTK 35/35, PN-отказов 0, ETW Lost 0, Done и Park. Обесточивает владелец, без WARM.
- [Пакет](build/package-0.7.0.67.txt), [дифф](build/diff-0.7.0.66-67.patch), [план](build/run-plan-0.7.0.67.md). Пул 511, резерв 4, FIFO 1024 NBL. В Protected пока до oem91.inf.

## Открытые вопросы
1. TX — вверх/вниз 0,880 и 0,686. Во второй паре ниже цели, не провал. Обе пары в одном минутном интервале. PnCandidates 727, все OtherRing, Unexplained 0.
2. WLFW mem fallback. WLFW mem_req 7 МБ + выравнивание → 15,4 МБ ниже 4 ГБ; при фрагментации старт невозможен. Первый M7-11 остановлен на 0xC000009A. [QMI](build/notes/boot-qmi.md).
3. Ping 110 мс на телефоне. В M7-11b с Ubuntu максимум 32 мс, один локальный отказ «Нет ресурсов».

## Готово впрок
- REO — [проект](build/notes/reo-cmd.md), reo_regs.h только скриптом.
- [План M7](build/m7-plan.md); D5b — [m7-d5b-plan](build/m7-d5b-plan.md) (R1 — 56, R2 — 58, R3 — 60, R4 — 61; при выключении — 62).

## Решения в силе
- Bus Master не трогать никогда. Halt не освобождает DMA. D5 (0x3008 из M0) не повторять, импульс — только R4 после R1–R3; D4/M2 сохранить.
- На ПК владельца ничего не запускать без задания. Код 10 ожидаем при маркере и после Halt.
- PMK — через временный `Services\wcn7850\WpaKey`, DPAPI; ключи, MIC, nonce не в ETW и не в файлы.
- 0x601A и T2H 0x30 не разбирать; имена событий — `tools/m4-symbols.ps1`.

## Окружение
- **Точка:** Ubuntu live 192.168.137.2 (ubuntu), свисток wlxXXXXXXXXXXXX = XX:XX:XX:XX:XX:XX, к. 44 HT40+, CCMP, rekey 60 с.
  Запуск `~/start-ap.sh` (hostapd → только `~/ap.log`). Копия без пароля + `restore.sh`: `build/ap/save-20261213`.
- **SSH:** по ключу (`ssh -o BatchMode=yes ubuntu@192.168.137.2`); после перезагрузки ноутбука ключ ставит владелец.
- **ap-check:** `tools/ap-check.ps1 -Mode Check|Tail|Restart` (Check и Tail по ключу проверены на H2); точка восстанавливается `~/save/restore.sh`.
- **Сеть ПК:** ICS Ethernet 3 → Ethernet 192.168.137.1 → ноутбук. Карта — «Ethernet 4», к ICS не привязана.
- Один прогон на цикл питания. Маркер снимает только run-m3b.ps1 внутри разрешённого прогона.
- **Пароль Wi-Fi** — только владелец, `wpa-key.ps1`.
- **Сборка:** [build.md](build/notes/build.md); ISO — `WCN_ISO`, по умолч. G:.

