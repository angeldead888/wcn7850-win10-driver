# Прогон 0.7.0.59 (M7-8, D5b R3: MHI RESET после M3) — 13.12.2026 13:59–14:05, oem84 — СТОП R3 на первом чтении (FFFFFFFF), записей R3 нет

План — [run-plan-0.7.0.59.md](run-plan-0.7.0.59.md), пакет — [package-0.7.0.59.txt](package-0.7.0.59.txt).

## 1. До gate (только чтение)
- Загрузка 13:55 после удержания DMA с 13:28 (обесточивание владельцем). Хеши 7/7 = package-0.7.0.59.txt, подписи SYS и CAT Valid, маркер на месте.
- ICS: Ethernet (частная), Ethernet 3 (общая); «Ethernet 4» не на ICS; маршрут по умолчанию — Ethernet 3. ping и ssh по ключу — ок.
- Точка ([ap-check-0.7.0.59.txt](ap-check-0.7.0.59.txt)): MATCHES, канал 44, 40 МГц, CCMP, rekey 60. `wpa-key.ps1 -Check`: ключ есть.

## 2. Запуск
`run-m3b.ps1 -Version 0.7.0.59 -Stage m7-8 -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; установлен **oem84.inf**.

## 3. R3 — стоп
| Шаг | Значения (сырые) |
|---|---|
| Перед R3 (после R2 Done) | MHICTRL 0x500, MHISTATUS 0x501 (M3), EE 2 — прочитаны |
| BHI INTVEC (база BHI + 0x20) | **0xFFFFFFFF** → стоп MmioLost, Step Before |
| BHI status | не читался (после стопа чтения прекращены; в событии 0x0 — значение по умолчанию, не прочитанное) |
| Записи R3 | **0**: MHICTRL RESET и INTVEC не писались (ResetWritten 0, IntVecWritten 0, AllowedCeWrite 0, AllowedBoot 0) |
| Затвор | M7R2Gate StageEnd: Frozen 1, BlockedAfterM3 0, AllowedR3 0 |
- После стопа ничего не выполнялось: тишины «AfterR3» нет, M5cDiag / M7R0 / Halt-проба REO не запускались (событий нет). Halt в прогоне не вызывался.
- Чип остался в M3 (MHICTRL 0x500), RESET не применён, force wake 1, DMA удержан.

**Вопрос ревьюеру.** В том же блоке BHI ExecEnv (0x28) читается нормально (EE 2), а INTVEC (0x20) в M3 даёт 0xFFFFFFFF.
Возможны два толкования: регистр в M3 так читается (не потеря связи; INTVEC до сброса никогда не программировался нами,
в qwz он только пишется, не читается), либо доступ к нему в M3 не работает. По правилу FFFFFFFF = стоп; дальше не гадаю.
Варианты для следующего шага: (а) не читать INTVEC до записи RESET (как qwz: только запись после сброса), а значение
снимать после; (б) читать, но FFFFFFFF именно у INTVEC не считать стопом, если MHICTRL/MHISTATUS/EE читаются. Решение за вами.

## 4. Прежнее (без изменений)
- Окно «Ping» (13:59–14:02): RegionsChanged 3 — CeArena 97, DpRings 16, RxBuf 1; суммы меняются.
- R1: QMI OFF ответ 28 мс; STOP 20 код 1 (29 мс), STOP 21 код 1 (15 мс); контексты 0x2 → 0x4; канал 21 — те же 2 пакета (ответ WLAN_MODE, DEL_CLIENT node 7 port 1).
- R2: M3 за 28 мс (2 опроса), SYSERR 0, EE 2 → 2, ForceWake 0x1, событие M3 (Data 0x05000000, тип 0x20) сырыми.
- ping 300/300, 2–31 мс; ADDBA TID 0 принят (REO Success), Response ACK; RekeyInstalled 5; PnCheckFailed 0, DropReplay 0;
  SysErrEvents 0; M7StopSummary Done за 10 мс.

## 5. После прогона
- PMK в трассе нет; `WpaKey` удалён; маркер на месте (14:06). ap-check Tail → [ap-0.7.0.59.log](ap-0.7.0.59.log); ping 2/2, ssh ок, hostapd 1.
- **Обесточивание обязательно** (чип в M3, DMA удержан с ~14:05). В `$Protected` добавить oem84.
