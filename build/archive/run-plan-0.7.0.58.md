# План прогона 0.7.0.58 (M7-7, D5b R2), подтверждён владельцем, выполнен 13.12 13:21 — ПРОЙДЕН

1. Владелец полностью обесточивает ПК (DMA удержан с 12:29 13.12), включает. Сверить package-0.7.0.58.txt и подписи.
2. Только чтение: маркер; «Ethernet 4» не на ICS, маршрут по умолчанию не через неё; `ping 192.168.137.2` и `ssh BatchMode` → отчёт.
3. Точка: `ap-check Check` по ключу (MATCHES, 44, HT40, CCMP, rekey 60); не поднята — сказать владельцу. `wpa-key.ps1 -Check`.
4. `run-m3b.ps1 -Version 0.7.0.58 -Stage m7-7 -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; oem — в отчёт (ожидается oem83).
5. Во время ping (120 с после AUTHORIZE): окно «Ping», 10 с сумм 5 областей по 100 мс. После M7Disconnect: R1 как в 0.7.0.56 → если M0: MHICTRL = M3 (одна запись, затвор MMIO закрыт) → MHISTATUS = M3 ≤ 1 с → 10 с тишины «AfterM3».
6. Сразу `ap-check Tail` → build\ap-0.7.0.58.log; снова ping и ssh → отчёт. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте.
7. Успех: M7R2 Done, M3Ms ≤ 1000, SysErr 0, EeSame, ForceWake 0x1; «Ping» — суммы меняются; «AfterM3» — RegionsChanged 0, CtrlNew 0; M7R2Gate (StageEnd, Halt) BlockedAfterM3 0; R1 и прежнее (ping ≥ 297/300, GTK ≥ 4, BA, M7Disconnect Done) без изменений.
8. Стоп (сырые значения, дальше ничего не писать, без повторов): M3Timeout, SysErr, MmioLost (FFFFFFFF). После записи M3 — ни одной записи MMIO и doorbell, включая Halt (затвор). Отчёт build\mhi-0.7.0.58-m7-7.md (по номеру сборки; в задании — 0.7.0.57).
9. После прогона чип в M3 (или M0 при стопе), RESET не делается, force wake остаётся 1, DMA удержан: обесточивание обязательно и при успехе.
