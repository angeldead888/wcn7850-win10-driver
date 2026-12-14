# Прогон 0.7.0.60 (M7-8, D5b R3: MHI RESET после M3) — 13.12.2026 15:58–16:04, oem85 — ПРОЙДЕН

План — [run-plan-0.7.0.60.md](run-plan-0.7.0.60.md), пакет — [package-0.7.0.60.txt](package-0.7.0.60.txt).
Правило ревьюера после 0.7.0.59: INTVEC 0xFFFFFFFF — не стоп ([отчёт 0.7.0.59](mhi-0.7.0.59-m7-8.md)).

## 1. До gate (только чтение)
- Загрузка 15:56 после обесточивания (DMA удержан с 14:05). Хеши 7/7 = package-0.7.0.60.txt, подписи SYS и CAT Valid, маркер на месте.
- ICS: Ethernet (частная), Ethernet 3 (общая); «Ethernet 4» не на ICS; маршрут по умолчанию — Ethernet 3. ping и ssh по ключу — ок.
- Точка ([ap-check-0.7.0.60.txt](ap-check-0.7.0.60.txt)): MATCHES, канал 44, 40 МГц, CCMP, rekey 60. `wpa-key.ps1 -Check`: ключ есть.

## 2. Запуск
`run-m3b.ps1 -Version 0.7.0.60 -Stage m7-8b -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; установлен **oem85.inf**.

## 3. R3 (сырые значения, M7R3Reg)
| Точка | MHICTRL | MHISTATUS (состояние) | SYSERR | EE | BHI INTVEC | BHI status |
|---|---|---|---|---|---|---|
| BeforeReset | 0x500 | 0x501 (M3) | 0 | 2 | 0xFFFFFFFF (IntVecRead 0, записано, не стоп) | 0x87FB3DD9 |
| AfterReset | 0x0 | 0x101 (1) | 0 | 2 | 0x0 | 0x87FB3DD9 |
| After5s | 0x0 | 0x101 (1) | 0 | 2 | 0x0 | 0x87FB3DD9 |
- Записи R3: MHICTRL = 0x2 (целиком), затем BHI INTVEC = 0 — ровно 2 (ResetWritten 1, IntVecWritten 1, Writes 2).
- Бит RESET снят на 2-м чтении: **15 мс** (тайм-аут qwz 24 мс; опрос 10 мс). События control ring за R3: 0.
- После сброса поле состояния MHISTATUS = 1, бит 0 (0x1) не менялся; значения только записаны, не толкуются.
- Затвор (M7R2Gate StageEnd): Frozen 1, **BlockedAfterM3 0**, **AllowedR3 2** (CeWrite 1, Boot 1); других записей после M3 нет.
- Тишина «AfterR3» 10 с: 101 выборка, RegionsChanged 0 (5 областей), CtrlNew 0 (baseline 1 — событие M3 из R2), CtrlSysErr 0;
  через 5 с MHISTATUS 0x101, EE 2, SysErrFree5s 1. Нет FFFFFFFF, кроме INTVEC до RESET.
- Halt в прогоне не вызывался (ProblemCode 0); M5cDiag, M7R0, проба REO после этапа не запускались.

## 4. Прежнее (без изменений)
- Окно «Ping»: RegionsChanged 3 — CeArena 96, DpRings 22, RxBuf 5; MhiArena и IpcrRx 0.
- R1: QMI OFF ответ 32 мс; STOP 20 и 21 код 1 по 15 мс; контексты 0x2 → 0x4; канал 21 — те же 2 пакета (ответ, DEL_CLIENT node 7 port 1).
- R2: M3 за 19 мс (2 опроса), SYSERR 0, EE 2 → 2, ForceWake 0x1, событие M3 (Data 0x05000000) — как прежде.
- ping 300/300, 2–58 мс (максимум выше, чем 31 мс в 0.7.0.59; записываю); ADDBA TID 0 принят, Response ACK;
  RekeyInstalled 5; PnCheckFailed 0, DropReplay 0; SysErrEvents 0; M7StopSummary Done за 11 мс.

## 5. После прогона
- PMK в трассе нет; `WpaKey` удалён; маркер на месте (16:05). ap-check Tail → [ap-0.7.0.60.log](ap-0.7.0.60.log); ping 2/2, ssh ок, hostapd 1.
- Чип после R3: MHICTRL 0, состояние 1, INTVEC 0, force wake 1; DMA удержан с ~16:04 — **обесточивание обязательно**. В `$Protected` добавить oem85.
