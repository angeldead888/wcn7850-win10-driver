# 0.7.0.52 / oem78.inf — M7-2 (REO-1: одна GET_QUEUE_STATS TID 0): пройден

Прогон 12.12.2026 18:46–18:52, после обесточивания (выключение 18:36, загрузка 18:45). Команда:
`run-m3b.ps1 -Version 0.7.0.52 -Stage m7-2 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300`.
Трассы: `build/wdi-0.7.0.52-m7-2-manual-*`, точка — `build/ap-0.7.0.52.log`. Выборка событий из XML — PowerShell по имени задачи.

## Итог против критериев
| Критерий | Результат |
|---|---|
| Gate как прежде | Status 0xC0000021, EE 0, BHI 2, DmaRetained 0 |
| Success ≤ 1 с | ReoCmdResult Success, 16 мс, 1 опрос (10 мс) |
| Номер 1, тег 0x11D, длина 104 | CmdNum 1, Tag 0x11D GetQueueStats, Length 104, Exec Success, ExecTime 0 |
| num_mpdu ≈ наш счётчик TID 0 | NumMpdu 329 / NumMsdu 329; **наш M7Tid0 дал 0 (ошибка классификации, ниже)**; независимый счёт: unicast, отданный Windows, — 329 (M6Stop UnicastUp 329, NDIS «unicast 329») — совпадает точно |
| SYS_ERR 0 | SysErrEvents 0 (M5cStop, M6Stop) |
| ping ≥ 297/300 | 300/300, мин 2, ср 14 (точнее 14,7), макс 66 мс; ни одного > 100 мс |
| ≥ 4 смен GTK | RekeyInstalled 6 (5 в окне ping), все status 0; на точке 6 group handshake completed |
| DropReplay 0 | 0 |
| Стоп-события | ReoNoStatus / ReoFailed / ReoUnexpected — нет; ReoUnexpected 0, ReoHpBad 0, ReoPending 0 |

## REO
- ReoRingProbe ×5: DpInit, PeerAssoc, AfterPing — все 0 (AllZero, AsExpected). AfterCmd и Halt — CmdTpSlot 0xC = 0x3020 0xC, StatusHpSlot 0x1C = 0x30ac 0x1C, StatusEntries 1, AsExpected 1 (ReoNotExpected 0). Слот tp кольца команд карта действительно пишет: REO забрал запись.
- ReoCmd Raw48: `32A20000 00000000 01000100 00706799 0…` — tl 0xA232, номер 1 | STATUS_REQUIRED, qdesc 0x99677000 (блок M5a2, TID 0, < 4 ГБ, выравнивание 128), CLEAR 0.
- Статус (Raw112): `3AA20100 00000000 01000000 53E31714 48010000 …(PN 0)… 785BD512 785BD512 …(bitmap 0)… 00000000 00000000 48010000 49010000 49010000 9C720000 01000000 00005011`.
- ReoQueueStats: Ssn 328, CurIdx 0, PN 0, LastEnqueue = LastDequeue 0x12D55B78, RxBitmap 0, MpduCount/MsduCount в окне 0, Timeout 0, Fdtb 0, Duplicate 0, **FioCount 328**, BAR 0, **NumMpdu 329, NumMsdu 329**, TotalBytes 29340, Info4 0x1 → **LateRxMpdu 1**, WindowJump2k 0, Looping 1 (info5 0x11500000 сырым: старшая тетрада 1).
- Вывод: очередь TID 0 пира приняла 329 MPDU по 1 MSDU, все в порядке (FIO 328 + 1 поздний), дубликатов нет. Окно BA 1 (A-MPDU не согласован, ADDBA не отвечаем). ssn 328 — следующий ожидаемый номер.

## Наш счётчик TID 0 — ошибка
`M7Tid0` требовал бит QoS (fc & 0x80) в FrameControl из mpdu_start. В трассе FrameControl кадров точки — 0x0208 даже при Tid 7 (EAPOL, RxDecrypt1): в этом поле бита QoS нет, поэтому все 431 кадр ушли в RxNonQos, RxTid0* = 0. Признак QoS надо брать иначе (tid дескриптора + флаг QoS из mpdu_start, без fc) — в следующей сборке, по заданию.

## Decrypt1 (2 кадра)
Оба — EAPOL (0x888E) от точки, TID 7, UpMs 0 и 31, KeyStep 0, Seq 0 и 1, MsduLen 131 и 187: сообщения 1 и 3 4-way до установки PTK, открытые по стандарту. Заголовок + LLC в RxDecrypt1, без полезной нагрузки.

## Пик ping против RekeyInstalled
RekeyInstalled: 18:47:26.541, 18:48:26.522, 18:49:26.523, 18:50:26.509, 18:51:26.515 (+ 18:52:26.501 после ping). Максимумы ping: 66 мс в 18:47:17.771 (#17) и 18:49:33.928 (#152), 58 мс #32 18:47:32.863, 55 мс #137, 53 мс #77. Ответы в ±2 с от каждой смены ключа — 7–16 мс. Связи пиков со сменой GTK нет. (Время строк ping — с 0.7.0.52, в -net.txt.)

## Прочее
- ADDBA от точки: 16 через MGMT_RX (как в M7-1), DELBA 17; не отвечали. RxNotDataRaw 0.
- M7R0 Failed 0, BhieOffset 0x224. M6Stop KeysOk, LinkUpMs 330017.
- Точка: 4-way в 15:47:02 UTC, 6 group handshake за окно, 7-й после окна без ответа → AP-STA-DISCONNECTED, «did not acknowledge deauth»; строк «not associated STA» в этом прогоне нет.
- После: «PMK в трассе: нет», WpaKey удалён, маркер на месте, устройство oem78, код 0. oem78 не внесён в `$Protected`. **DMA удержан с 18:52 — перед следующим прогоном обесточить.**
