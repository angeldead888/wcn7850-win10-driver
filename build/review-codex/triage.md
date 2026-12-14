# REV-0: разбор ревизии Кодекса (код 0.7.0.63, только чтение, 13.12.2026)
Строки — `src/` 0.7.0.63. П = подтверждён, Ч = частично, Н = не подтверждён. «mock» — как воспроизвести до правки.

| # | Итог | Где | Суть проверки / mock |
|---|---|---|---|
| CR1 | П | wdi_miniport.c:4873, 5274, 5053–5056, 5352–5371; d5b_r1.c:420–427 | ready=1 только в M5aWait; выход NotFound до него — без Park (запрос NotServed). Ошибка KeyUp < 330 с без запроса → Link 1, Disconnected 0 → NoDisconnect. mock: WcnStopChip c link=1, disconnected=0 + модель «фаза × причина» выхода потока |
| CR2 | Ч | wdi_miniport.c:4105–4109, 6252–6255; d5b_r1.c:453–463 | NotServed тоже сигналит stop_done → вызывающий пишет Answered (подтв.). NoContext при обслуженном — гонка, только теоретически. mock: AWait возвращает 1 без WcnStopChip → итог должен быть NotServed, сейчас Answered |
| CR3 | П | boot_mmio_windows.c:9–26; wdi_miniport.c:3670–3712, 782–788 | PassOnce: проверка Sealed и запись pass_site не атомарны; Gate→запись — разрыв; глобально, не на адаптер; чтения BHI не проверяют removed. mock: tests/gate.c — Seal между проверкой и присвоением (хук) → запись проходит |
| CR4 | П | d5b_r1.c:43–64; wdi_miniport.c:3954–3980, 6069–6077 | Чужие события → continue без проверки срока; статусы ZwSetValueKey не проверены; StopAndWait ждёт поток без срока. mock: r1.c — poll всегда отдаёт чужое событие → STOP не кончается |
| CR5 | П | wdi_miniport.c:6494–6499 | Отказ ObReferenceObjectByHandle — только NT_ASSERT; a->thread NULL → Halt не ждёт поток. Практически не отказывает. mock: нет (NDIS) — вынести «создать+сослаться» в функцию с подменой |
| CR6 | П | wdi_miniport.c:4594–4605, 4614–4677, 5365 | Тайм-ауты шагов не ставят abort → Done, m7_disconnected=1 (так задумано в M7-3, но итог неоднозначен). mock: модель M7Disconnect нет — нужен вынос шагов в portable |
| CR7 | П | rx_pn.c:37–56, 96–107; wdi_miniport.c:2622, 2686–2708 | Выдаётся всё, кроме Replay (Learn/Off/NoKey/Format/Candidate); Format/NoKey одного слота → stop для всех; Learn хранит последнее, не максимум. mock: m6g.c — Format на слоте 3, затем повтор на слоте 0 → сейчас Off (выдан) |
| CR8 | П | wdi_miniport.c:1368–1382, 3241–3261, 5280–5292; m6_step.c:30–40 | Переход автомата только по status; vdev 0; key_done — последний; M6PnKey при несовпадении не отменяет переход; key_frame стирается первым же событием. mock: m6st.c — KeyDone с чужим mac/idx → сейчас переход |
| CR9 | П | wpa.c:335–347; wdi_miniport.c:2469–2470; m6_step.c:61–65 | message=1 до проверки replay/info → ++m1 при Ignore; m2_sent=0 → ни NoM1, ни NoM3: вечное ожидание. mock: m6.c+m6st.c — M1 с повторным replay → WcnM6Stop всегда NULL |
| CR10 | П | wdi_miniport.c:2435–2440; m6_step.c:42–44 | group1 растёт и на Open/Busy, не сбрасывается → BadDecrypt выключен навсегда (диагностика). mock: m6st.c — group1=1, через 10 мин status 2 → 0 |
| CR11 | Ч | wdi_miniport.c:1825–1827, 5291–5292, 6243–6249, 1961–1967; wmi_m6.c:59–62 | Копия ключа в CE стирается только по событию (подтв.); WPA живёт в Park (подтв.). ETW: сырой SERVICE_AVAILABLE и INSTALL_KEY_COMPL целиком — от карты, наших ключей в них нет (утечки нет). mock: CE-кольцо с меткой «ключ» → отказ отправки/нет события → метка жива |
| CR12 | П | wdi_miniport.c:1409–1412 vs 1424, 2677; reo_cmd.c:272 | BA по MGMT до RxStatus; в данных addr2≠BSSID не проверен; ответ копирует policy (delayed → Success). mock: reo.c — ADDBA с policy 0 → WcnBaRespFrame Success; m7.c — RxStatus с ошибкой → M7BaFrame принят |
| CR13 | П | wmi_m4d.c:123–133; wmi_m5a.c:49–55, 89–90; wdi_miniport.c:1969–1994 | SSID: первый в выборе, последний в BSS; дубли не отвергаются. VDEV_START_RESP: status ≠ 0 — только в лог (как qwz). mock: m5a.c — два SSID IE разных → кандидат по первому, ASSOC по второму |
| CR14 | П | reo_cmd.c:124; wdi_miniport.c:4287–4337 | UPDATE: длина TLV не проверяется; first+n == entries пропускается проверкой 4288, а hp оборачивается в 0 → written < first+n, 100×10 мс, ответы потеряны. mock: reo.c — tp на entries−n, hp=0 после n записей |
| CR15 | П | rx_m5c.c:170–180 | addr4 (p+24) при msdu_len 24–29 читается до проверки длины; буфер 2048 → за память не выходит. mock: m5c.c — FromDS+ToDS, msdu_len 24, хвост буфера помечен → src из метки |
| N1 Pause | П | wdi_miniport.c:6540–6550, 6585–6597, 6629–6637 | Pause не закрывает TX (только RX); NBL с несколькими NB — частично в очереди при общей ошибке. mock: ndis.c — модель QueueFrame с running=0 → сейчас SUCCESS |
| N2 MSI | Ч | wdi_miniport.c:136–147; d5b_r1.c:471–477 | ISR возвращает FALSE для своего MSI при stopping (признак «не моё») — подтв.; BugCheck при 0 — только Interlocked-флаги, безопасно (Н для этой части). mock: нет (NDIS) |
| N3 Power | П | wdi_miniport.c:6787–6793 | Короткий буфер SET_POWER → stopping, хотя ответ NOT_SUPPORTED. mock: ndis.c — OidSet с bytes 0 |
| N4 OID | Ч | wdi_miniport.c:6765–6768, 6723–6724 | filter без oid_lock (одно слово, атомарно — Ч); ifInDiscards включает ifInErrors (П); lookahead не ограничен (П). mock: ndis.c |
| R1 DMA | Ч | wdi_miniport.c:6153–6208, 6225–6249 | Опубликованное не освобождается (по замыслу), учёт — флаги *_published; опасна тёплая перезагрузка без R1–R4 (WARM-1/4: карта пропала). Гипотеза о чужой памяти не проверена. mock: dma_lifetime.c — только старый путь |
| R2 PN | П | = CR7; wdi_miniport.c:4437–4450 | + TID 16/non-QoS unicast: PN_CHECK нет, Candidate выдаётся. mock: m6g.c, слот 16 |
| R3 Стоп | П | = CR1, CR2 | mock: r1.c — матрица фаз |
| R4 Затвор | Ч | = CR3 | Гонка узкая (Timeout во время R3/R4); чтения BHI без removed — П |
| R5 Ключ | П | = CR8 | |
| R6 Остатки | Ч | = CR11 | Утечки в ETW нет; копии в памяти — П |
| R7 Pause | П | = N1 | |
| R8 Поток | П | = CR4, CR5 | |
| R9 BA | П | = CR12; wdi_miniport.c:4717–4721 | Повтор ADDBA → результат AddbaRepeat (стоп этапа) |
| R10 RX | Ч | wdi_miniport.c:2340–2348 | Неудача refill — буфер остаётся у хоста, повтора нет (П); нагрузка не проверялась (гипотеза). mock: модель кольца refill с полным кольцом |

## Влияет на обычный путь
- ping/данные: CR7/R2 (PN — выдача без проверки, Off для всех), CR15, N1 (Pause/TX), R10 (refill).
- 4-way: CR9 (вечное ожидание после «пустого» M1), CR8 (переход по чужому подтверждению).
- GTK: CR8 (M6RekeyKey), CR10 (BadDecrypt выключается), CR7 (начальный PN группы).
- BA: CR12 (RxStatus, addr2, policy), CR14 (REO на границе кольца).
- M7Disconnect: CR6 (Done при тайм-аутах).
- R1–R4: CR1 (NoDisconnect/без Park), CR2, CR3, CR4 (срок STOP, Halt без срока).

## План H1 «закрыто по умолчанию» (сборка 0.7.0.64)
1. rx_pn: выдача только при Ok; Learn/Off/NoKey/Format/Candidate — отбрасывание с причиной (счётчики); Off по слоту.
2. TID 16 / non-QoS unicast: проверка PN хостом по своему слоту или отказ — решение по тесту m6g.
3. Начальный PN группы — из Key RSC M3/G1 (как net80211 ieee80211_input), сверка в notes; Learn — максимум, не последнее.
4. INSTALL_KEY: ожидание {vdev, peer, тип, индекс}, событие обрабатывается один раз; чужое — отказ без перехода (m6_step).
5. BA: RxStatus до M7BaFrame, addr2 = BSSID в пути данных, policy ≠ immediate → отказ (reo_cmd).
6. CE-копия ключа стирается после завершения отправки (CE TX completion), не по событию; WPA стирается до Park.
7. Единый белый список ETW (WcnWmiLoggedBytes/WcnKeyedLoggedBytes) для всех сырых путей, включая SERVICE_AVAILABLE.
8. rx_m5c: addr4 только после проверки msdu_len ≥ заголовка; модель с буфером по концу кадра.
9. M1: m1 только для принятого M1; срок NoM1 до m2_sent (CR9); group1 — только Taken, срок смены GTK (CR10).
10. Для каждого — mock-тест, падающий на 0.7.0.63 и проходящий после; дифф и package — ревьюеру до прогона.

## План H2 «NDIS и остановка» (сборка после H1)
1. Pause: tx_paused под tx_lock до ожидания RX; Send → NDIS_STATUS_PAUSED; Restart открывает; NB-список целиком или ничего.
2. Initialize: отказ ObReferenceObjectByHandle → stopping, ожидание по дескриптору, ошибка Initialize.
3. Исполнитель гашения на всех выходах потока: матрица фаза × причина (до MAC, до ассоциации, ошибка до 330 с, Park, конец).
4. stop_done несёт результат и номер сессии, публикуется до сигнала; NotServed ≠ Answered.
5. Абсолютные сроки: STOP R1 проверяет срок на каждом событии; Halt ждёт поток с пределом и отчётом.
6. Затвор на адаптер: решение + запись под одной блокировкой (без ожиданий); Seal атомарно гасит пропуск.
7. Удаление: чтения BHI/CE проверяют removed.
8. REO: граница кольца — заранее (first + n ≥ entries → разбить), затем обороты и сопоставление по номеру.
9. SET_POWER/OID: неверный ввод без изменения состояния; lookahead ≤ максимума; discards без errors.
10. Mock: r1.c (матрица, срок), gate.c (гонка через хук), reo.c (граница), ndis.c (Pause/OID); дифф ревьюеру до прогона.
