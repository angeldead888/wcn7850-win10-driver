# MMIO, MHI, прерывания, wake, правила DMA

WCN7850 использует динамическое окно: selector 0x310C, enable 0x40000000, банк из битов адреса 24:19, апертура 0x80000 и смещение по младшим 19 битам. Ниже 0x80000 доступ прямой. Порог 0xFE0 относится к runtime wake после инициализации. Force wake 0x3004 сверять отдельно с MHI wake doorbell. Выбор банка, read-back и доступ сериализовать. Каждое чтение 0xFFFFFFFF логировать с логическим адресом и состоянием wake, при потере обязательного регистра завершать этап.

MSI MHI — 0–2, control/data event rings — 1/2. CE — пять векторов 3–7 по конфигурации qwz, проверить фактическое выделение Windows. Опрос CE — основной путь, MSI будит обработчик. Увеличить MHI event ring 0 с 32 до 256 элементов, пересчитать арену и проверить отсутствие пересечений. Все новые DMA-диапазоны целиком ниже 4 ГиБ, с проверкой выравнивания. Публикация означает удержание до полного снятия питания. [OpenBSD PCI/MMIO](https://raw.githubusercontent.com/openbsd/src/master/sys/dev/pci/if_qwz_pci.c)
- PCIe-local force wake в qwz пишет 1 в 0x3004 и ждёт 5 мс. Runtime wake использует отдельный MHI doorbell по CHDBOFF + 8×127, запись старшего слова перед младшим. M3a удерживает runtime wake на время CE и снимает при успешном READY в M0. Force wake остаётся выставлен до обесточивания. Состояние Windows проверяется по MHISTATUS и по чтению обязательных MMIO. [OpenBSD PCI/MMIO](https://raw.githubusercontent.com/openbsd/src/master/sys/dev/pci/if_qwz_pci.c)
- MSI на кольцах программируется адресом и данными записи NDIS, начиная с MessageId 3. Сопоставление CE использует остаток от деления номера CE на доступное число векторов. CE4 работает без MSI. При отсутствии допустимого CE MSI используются DMA writeback и опрос.

## STOP каналов и WLAN_MODE OFF (M7-6, 0.7.0.56, D5b R1)
- qwz: STOP_CHAN = 17 (0x11), completion 0x21, код 1 = success, ожидание 5 с (if_qwz_pci.c 2269, 2258, 2319-2353); канал
  останавливается только в состоянии ENABLED (после START, 2857); wake-doorbell до и после (2361-2375).
- У нас командное кольцо: START 20/21 в слотах 0/1, STOP 20/21 — в 2/3 (`WcnIpcrStopCommand`, проверка WP). Doorbell 0x70.
- WLAN_MODE OFF = ATH12K_FIRMWARE_MODE_OFF 4 (qwzreg.h:6804), hw_debug 0; тайм-аут 1 с для OFF — не ошибка (qwz.c 9320-9324).
- Порядок R1 — `src/d5b_r1.c`, тест — `tests/r1.c`.

## M3 перед сбросом (qwz, M7-7 / 0.7.0.57, не испытано)
- qwz_pci_power_down (qwz-if_qwz_pci.c 2401–2422): после STOP каналов и слива колец, если MHISTATUS[15:8] = M0 (2) —
  qwz_mhi_set_state(M3): MHICTRL (0x38) поле 15:8 = 5, прочие биты сохраняются; затем MHISTATUS каждые 10 мс, до 100 раз.
  Тайм-аут qwz только печатает. Значения сверяет wcn-constants.ps1 (группа MHI, файл qwz-if_qwz_pci.c).
- У нас (WcnR2Run): одна запись, события управляющего кольца читаются копией курсора без doorbell; после записи M3
  на карту больше ничего не пишется.
- 0.7.0.58: затвор MMIO (boot_mmio_windows.c WcnMmioGate) закрывается сразу после записи M3 и до выгрузки драйвера не
  открывается: BHI/BHIE, doorbell колец событий, M1Doorbell, окно и запись CE отказывают и считаются (M7R2Gate, Halt).
  Force wake (0x3004 = 1) после M3 остаётся, только читается.

## MHI RESET после M3 (qwz, M7-8; пройден на 0.7.0.60)
- qwz_mhi_reset_device(force) (2975–3011): MHICTRL = MHI_CTRL_RESET_MASK (0x2) целиком, не OR; ждать снятия бита
  (qwz_mhi_await_device_reset 3138–3158: 2 чтения через 12 мс, 24 мс); затем BHI INTVEC (база BHI из 0x28, + 0x20) = 0.
- У нас WcnR3Run: опрос 10 мс в пределах 24 мс (последний на 24 мс); две записи проходят затвор по одной (WcnMmioPassOnce).
  WcnMhiRequestShutdown (control | 2, без INTVEC) расходится с qwz и в R3 не используется.

## Сброс SoC после RESET (qwz_pci_sw_reset(false), M7-9; пройден на 0.7.0.61)
- qwz 2018–2033: 100 мс → clear_vector (BHIe база + 0x3C/0x44/0x70/0x78 = 0; у qwz база 0x324, у нас из MHI 0x2C = 0x224)
  → clear_dbg (cookie 0x1F80500, WARM_SW_ENTRY 0x1F80504 := 0, RESET_CAUSE 0x1F8060C — у нас не читаем) → 0x3008 V=1, 10 мс,
  V=0, 10 мс, чтение → reset_device(force=0): RESET только при SYSERR. Перед этим qwz снимает DEVICE_INIT_DONE: без wake.
- WLAON выше 0x80000 — через окно 0x310C (селектор 0x4000003F, одна запись на 500 и 504). После импульса окно обнуляется
  (ath12k восстанавливает), нам оно больше не нужно.
- 0x3008: снятие = первое чтение & ~1 (как qwz); чтения после записей — только flush (ath12k), FFFFFFFF в них не стоп.
- PBL (FreeBSD): EE 0, SYSERR 0, RESET 0 за 1 с; эталон — MHICTRL/MHISTATUS/EE при Open до прошивки (gate). Ответы ревьюера —
  [m7-9-check.md](../archive/m7-9-check.md).
- 0.7.0.61: после импульса MHISTATUS 0xFF04 (SYSERR) → RESET 23 мс → PBL сразу, = эталон Open; WARM_SW_ENTRY 0 не держит (0x014B6E65). Тёплая перезагрузка после R4 — карта на месте (WARM-2).

## Гашение при выключении Windows (M7-10, 0.7.0.62, план M7 п.9; засчитан 13.12 по WARM-4)
- NDIS: ShutdownEx(PowerOff) — PASSIVE, ожидания и Ndis* можно, срока нет; после него Halt не вызывается. BugCheck на
  NDIS ≥ 6.30 без REGISTER_BUGCHECK_CALLBACK не вызывается вовсе. Разбор и решения ревьюера — [m7-10-check.md](../archive/m7-10-check.md).
- Контекст R1–R4 есть только в рабочем потоке: после окна (M7Disconnect) поток ждёт запроса (M7Park, кольца не
  обслуживаются, wake держится); Shutdown/Halt ставят флаг запроса (не `stopping`), ждут ≤ 30 с; нет ответа — затвор
  запечатан, ни одной записи. R1–R4 без окон тишины, один раз за загрузку драйвера. Итог — реестр `Services\wcn7850\M7Stop`.
- Быстрый запуск и гибернация выключены (проверка run-m3b): «Завершение работы» тоже полное, через ShutdownEx.
- ShutdownEx вызывается уже после закрытия ETW и реестра (M7-10b, AutoLogger): M7Stop в реестре при Shutdown
  не появится (для Halt — остаётся); итог при выключении — только по наличию карты после тёплой перезагрузки.

## Тёплая перезагрузка: состояние чипа → карта (WARM-0…4, 13.12.2026)
| Прогон | Версия / INF | Состояние чипа перед перезагрузкой | Карта после |
|---|---|---|---|
| WARM-0 | 0.7.0.60 / oem85, только маркер | не запускался (PBL, gate) | на месте, код 10 |
| WARM-1 | 0.7.0.60 / oem85 | R1–R3 в конце окна (MHI RESET, INTVEC), без R4 | **пропала** (и порт bus 4 dev 5) |
| WARM-2 | 0.7.0.61 / oem86 | R1–R4 в конце окна → PBL (EE 0, = эталон gate) | на месте |
| WARM-3 | 0.7.0.62 / oem87 | AMSS/M0 после M7Disconnect, R1–R4 в ShutdownEx | на месте, код 10 |
| WARM-4 | 0.7.0.63 / oem88, StopOnShutdown 0 | AMSS/M0 после M7Disconnect, ShutdownEx только флаги (wake снят потоком) | **пропала** (и порт) |
| H2 по WARM-3 | 0.7.0.65 / oem90, StopOnShutdown 1 | M7Park после M7Disconnect Done, до Kernel-Power 109 прошло 99,934 с, M7Stop отсутствует | [карта на месте](../archive/mhi-0.7.0.65-h2.md), код 10, порт OK, WHEA/BugCheck 0 |
Вывод: тёплая перезагрузка сохраняет карту, только если чип приведён в PBL (R1–R4) — в окне или в ShutdownEx.
Отчёты: warm-0…4.md в build/.

## H2 · остановка и MMIO
0.7.0.65, до прогона. До готовности CE при невозможности гашения — NotServed, после выдачи MAC и штатного отказа поиска — Park. Конец KeyUp при рабочем I/O проходит через FinishLink даже раньше срока. Ошибка отключения запрещает R1–R4. Сессия на адаптер, ответ до сигнала. Время STOP проверяется на каждом событии. MMIO блокируется на время проверки и одной записи, при removed чтения возвращают отказ.
[IoCreateSystemThread](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iocreatesystemthread) удерживает объект драйвера до выхода потока. При тайм-ауте ожидания 30 с — HaltWorkerTimeout, запрет MMIO, контекст удерживается. Это аварийный путь с потерей ресурсов до обесточивания. Срок ответа на запрос и срок ожидания потока учитываются отдельно. [План](../archive/run-plan-0.7.0.65.md).
