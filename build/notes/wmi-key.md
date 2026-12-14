# WMI: ключи CCMP — INSTALL_KEY, порядок, RSC (M6)

Код: `src/wmi_m6.c`, порядок — `src/m6_step.c`, смена GTK — `src/m6_rekey.c` (подключён в 0.7.0.50, шаг 5b пройден). Тесты `m6key`, `m6st`, `m6g`. 4-way — [wpa.md](wpa.md).

## Команда и ответ
- VDEV_INSTALL_KEY 0x5009, TLV 0x60, тело 104 байта + TLV ARRAY_BYTE 0x11 с ключом 16 байт; с заголовком WMI всего 128. qwz.c:17590, 721; [раскладка](../archive/ref-layout-m6-step0.md).
- Поля: vdev, адрес **BSSID и для PTK, и для GTK**, idx (PTK 0, GTK — из KDE, 1–2), flags PAIRWISE 0 / GROUP 1, cipher CCM 4, key_len 16, RSC. txmic_len и rxmic_len — 0 (8 только у TKIP).
- `is_group_key_id_valid`, `group_key_id`, `key_tsc_counter`, `key_global_rsc_counter`, `wpi_*` не ставят ни qwz, ни ath12k — у нас 0.
- Ответ 0x5003, TLV 0x2A, 24 байта: vdev, адрес, idx, flags, status. qwz.c:12186. Сверять всё; status ≠ 0 — стоп. На железе (0.7.0.46): оба 0, через 1–2 мс.

## Порядок
1. M4 передан (завершение TX со статусом 0) → PTK → ждать 0x5003 → GTK → ждать 0x5003.
2. Только потом AUTHORIZE (PEER_SET_PARAM 3), затем Send и link up. qwz.c:816–893.
3. Один и тот же ключ повторно **не ставить** (повтор M3 или Group1): это сбросит счётчик PN. На повтор только отвечаем.
4. Смена GTK: Group1 (расшифрован картой) → INSTALL_KEY с новым idx → 0x5003 → Group2 с PROTECTED. Открытый Group1 — отказ. Точка чередует idx 1 и 2, старый ключ остаётся в карте.
   На железе (0.7.0.50, точка Ubuntu, rekey 60 с): 5 смен за 300 с, KeyId 1↔2, INSTALL_KEY status 0, Group2 TX Ok 5/5, ответ точке через 10–16 мс; первый multicast по новому ключу — PN 1, DropReplay 0 ([отчёт](../archive/mhi-0.7.0.50-m6-5b2.md)).
5. При завершении этапа deauth не шлём: точка держит станцию до первой смены GTK без ответа, затем deauth 16. Корректное отключение — M7.

## RSC
- 8 байт Key RSC из M3 или Group1, порядок LE: младшие 6 байт — PN последнего кадра точки. Так у обоих эталонов. На железе всегда приходил нулевой (в том числе во всех Group1 в 5b), **порядок байтов не проверен**.
- От него же отсчитывает проверка на хосте: `WcnPnKey` (`src/rx_pn.c`), после 0x5003.

## Секреты
- Тело команды и чужие события в ETW не писать: только `WcnWmiLoggedBytes` (команда) и `WcnKeyedLoggedBytes` (события: 8 байт, 0x5003 целиком). Места — [m6-step3-etw.md](../archive/m6-step3-etw.md).
- Тело стирать сразу после отправки, ключ в буфере CE — после ответа 0x5003 (так и сделано).

## Банк TX
Шаг 4 и 5b прошли с банком 0x4A02 (без типа шифрования). Вариант с CCMP — 0x4A32: [патч](../archive/patch-bank-0x4A32.patch), не применён; расхождение с эталонами — [сверка 19–20](../archive/peers-check-19-20.md).

## H2 · CE
M6KeyWipe для каждого штатного стирания содержит Count и SendToWipeUs (QPC перед публикацией CE HP до момента после RtlSecureZeroMemory, включая ожидание проверки writeback). В M6Forget — KeyWipes, KeyWipeMaxUs, KeyWipesForced и KeyFrameLeft. Принудительное стирание не попадает в максимум. Mock использует синтетическую метку и часы. На железе ещё не проверено.

[Прогон 0.7.0.65 H2](../archive/mhi-0.7.0.65-h2.md) — 8 штатных стираний CE за 17–77 мкс от публикации, KeyWipesForced=0, KeyFrameLeft=0. Точка подтвердила 6 смен GTK.
