# План прогона 0.7.0.60 (M7-8, D5b R3; INTVEC 0xFFFFFFFF — не стоп), подтверждён владельцем, выполнен 13.12 15:58 — ПРОЙДЕН (oem85)

1. Владелец полностью обесточивает ПК (DMA удержан с 14:05 13.12, чип в M3), включает. Сверить package-0.7.0.60.txt и подписи.
2. Только чтение: маркер; «Ethernet 4» не на ICS, маршрут по умолчанию не через неё; `ping 192.168.137.2` и `ssh BatchMode` → отчёт.
3. Точка: ap-check Check по ключу (MATCHES, 44, HT40, CCMP, rekey 60); не поднята — сказать владельцу. `wpa-key.ps1 -Check`.
4. `run-m3b.ps1 -Version 0.7.0.60 -Stage m7-8b -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; oem — в отчёт (ожидается oem85).
5. Окно «Ping». После M7Disconnect: R1 → R2 (M3) → R3: регистры (INTVEC FFFFFFFF только записывается) → MHICTRL = 0x2 → RESET снят ≤ 24 мс (опрос 10 мс) → INTVEC = 0 → регистры → 10 с тишины, регистры и BHI через 5 с.
6. Сразу ap-check Tail → build\ap-0.7.0.60.log; снова ping и ssh → отчёт. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте.
7. Успех: M7R3 Done, ResetMs ≤ 24, SysErr 0, нет FFFFFFFF в MHICTRL/MHISTATUS/EE/BHI status; «AfterR3» RegionsChanged 0, CtrlNew 0; BlockedAfterM3 0, AllowedR3 2; прежнее без изменений.
8. Стоп (сырые значения, дальше ничего не писать, без повторов): ResetTimeout, SysErr, MmioLost (кроме INTVEC). Отчёт build\mhi-0.7.0.60-m7-8.md.
9. После прогона состояние чипа только записываем; DMA удержан — обесточивание обязательно.
