# Прогон 0.7.0.58 (M7-7, D5b R2: M3 после R1) — 13.12.2026 13:21–13:28, oem83 — ПРОЙДЕН

Задание M7-7 (в задании — 0.7.0.57; 0.7.0.57 не ставился, заменён 0.7.0.58 с затвором MMIO). План — [run-plan-0.7.0.58.md](run-plan-0.7.0.58.md),
пакет — [package-0.7.0.58.txt](package-0.7.0.58.txt). Задание A сдано до отчёта: [groupup-0.7.0.54-55.md](groupup-0.7.0.54-55.md).

## 1. До gate (только чтение)
- Загрузка 13:19 после удержания DMA с 12:29 (обесточивание владельцем). Хеши 7/7 = package-0.7.0.58.txt, подписи SYS и CAT Valid.
- ICS: Ethernet (частная) и Ethernet 3 (общая); «Ethernet 4» не на ICS; маршрут по умолчанию — Ethernet 3. ping 192.168.137.2 и ssh по ключу — ок.
- Точка ([ap-check-0.7.0.58.txt](ap-check-0.7.0.58.txt)): MATCHES, канал 44, 40 МГц (HT40+), CCMP, wpa_group_rekey 60, sudo -n есть. `wpa-key.ps1 -Check`: ключ есть.

## 2. Запуск
`run-m3b.ps1 -Version 0.7.0.58 -Stage m7-7 -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; установлен **oem83.inf**,
блокировка подтверждена. Трасса 382 с, 5097 событий, потерь 0. Вывод — `run-0.7.0.58-out.txt`, сводка — `wdi-0.7.0.58-m7-7-manual-summary.txt`.

## 3. R2 (M3)
| Критерий | Ожидание | Результат |
|---|---|---|
| Перед M3 | M0 | MHICTRL 0x200, MHISTATUS 0x201 (M0), EE 2 |
| Запись | одна, поле 15:8 = 5 | MHICTRL 0x200 → **0x500**, Writes 1 |
| MHISTATUS = M3 ≤ 1 с | ≤ 1000 мс | **0x501 (M3) за 16 мс**, 2 опроса |
| SYSERR | 0 | 0 (MHISTATUS до, после, через 5 с; событий SYSERR 0) |
| EE | прежний | 2 → 2, EeSame 1; через 5 с MHISTATUS 0x501, EE 2 |
| Событие смены состояния | сырыми байтами | R2Ctrl: Pointer 0x01569DAC01569D20, Data 0x05000000, Control 0x00200000 (тип 0x20 STATE_CHANGE, состояние 5 = M3) |
| Force wake | остаётся 1 | 0x3004 прочитан после M3: **0x1** — оставлен R1, как задумано, не писался |

## 4. Записи после M3 (затвор)
- M7R2Gate Point=StageEnd: Frozen 1, **BlockedAfterM3 0** (Boot 0, HostDoorbell 0, M1Doorbell 0, CeWindow 0, CeWrite 0) — ни один путь
  не пытался писать после M3; M5cDiag, M7R0 и Halt-проба REO не выполнялись (событий нет), wake doorbell 0 не писался.
- **M7R2Gate Point=Halt в трассе нет:** Halt в этом прогоне не вызывался — адаптер остался запущен (ProblemCode 0, «Ethernet 4»
  Disconnected), трасса остановлена раньше. Halt/Shutdown пройдут при выключении ПК, без трассы; затвор закрыт до выгрузки драйвера,
  поэтому запись не пройдёт и там, но счётчик Halt этим прогоном не подтверждён.

## 5. Тишина
- Контрольное окно «Ping» (13:24:23–13:24:33, 120 с после AUTHORIZE, во время ping): 101 выборка, **суммы меняются**: CeArena 95 раз
  (первое через 100 мс), DpRings 16 (201 мс), RxBuf 5 (4705 мс); MhiArena и IpcrRx 0 (QMI не шёл), CtrlNew 0. Окно чувствительно.
- После M3 «AfterM3» (13:27:54–13:28:04): 101 выборка, **RegionsChanged 0** по всем 5 областям, CtrlBaseline 1 (событие M3), **CtrlNew 0**,
  CtrlSysErr 0, SysErrFree5s 1.

## 6. Канал 21 после QMI OFF (M7R1Ch21)
- QmiOff, слот 33, 48 байт: QRTR DATA (1), node 7 port 1 → node 1 port 16384, size 14 — ответ WLAN_MODE (txn 29, Result 0, Error 0, 37 мс).
  Сырые: `01000000010000000700000001000000000000000E0000000100000000400000021D0022000700020400000000000000`.
- Drain, слот 34, 52 байта — тот пакет, что в 0.7.0.56 был «Data 52 байта»: QRTR **DEL_CLIENT (6, qwzreg.h:6542)**, node 7 port 0xFFFFFFFE
  (управляющий) → node 1, size 20; тело: cmd 6, node 7, port 1 — прошивка закрыла свой клиент WLFW (node 7, port 1) после OFF.
  Сырые: `010000000600000007000000FEFFFFFF000000001400000001000000FEFFFFFF0600000007000000010000000000000000000000`.

## 7. R1 и прежнее (без изменений)
- R1: QMI OFF ответ 37 мс (Result 0); STOP 20 код 1 за 16 мс, STOP 21 код 1 за 15 мс; контексты 0x2 → 0x4; Writes 4; Done за 84 мс.
- ping 300/300, 2–30 мс, TX отброшено 0; ADDBA TID 0 принят (Window 64, REO Success), Response ACK (AddbaRespAcked 1), повторов/DELBA нет.
- GTK: RekeyInstalled 6, RekeyAnswered 6; PnCheckFailed 0, DropReplay 0, PnCandidates 0; SysErrEvents 0; ошибочные кольца 0.
- M7StopSummary Done за 12 мс (Deauth reason 3, PeerUnmap, PeerDeleteResp, VdevStopped); точка: deauthentication reason 3, AP-STA-DISCONNECTED.

## 8. После прогона
- PMK в трассе нет; `WpaKey` удалён; маркер MhiColdTransferM2 на месте (13:29).
- `ap-check Tail` → [ap-0.7.0.58.log](ap-0.7.0.58.log) (ssh rc 0); ping 192.168.137.2 2/2, ssh ок, hostapd 1.
- Чип в M3, force wake 1, RESET не делался, DMA удержан с ~13:28: **перед следующим прогоном обесточить ПК.** В `$Protected` добавить oem83.

## 9. Для ревьюера
- Халт-ветка затвора не проверена трассой (см. п.4): нужен прогон с disable-device до остановки трассы, если это требуется.
- Пакет 52 байта из 0.7.0.56 объяснён: DEL_CLIENT прошивки после WLAN_MODE OFF.
