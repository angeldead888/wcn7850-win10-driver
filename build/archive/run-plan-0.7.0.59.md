# План прогона 0.7.0.59 (M7-8, D5b R3), подтверждён владельцем, выполнен 13.12 13:59 — СТОП R3 (INTVEC FFFFFFFF), записей R3 нет

1. Владелец полностью обесточивает ПК (DMA удержан с 13:28 13.12, чип в M3), включает. Сверить package-0.7.0.59.txt и подписи.
2. Только чтение: маркер; «Ethernet 4» не на ICS, маршрут по умолчанию не через неё; `ping 192.168.137.2` и `ssh BatchMode` → отчёт.
3. Точка: ap-check Check по ключу (MATCHES, 44, HT40, CCMP, rekey 60); не поднята — сказать владельцу. `wpa-key.ps1 -Check`.
4. `run-m3b.ps1 -Version 0.7.0.59 -Stage m7-8 -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; oem — в отчёт (ожидается oem84).
5. Окно «Ping» как в M7-7. После M7Disconnect: R1 → R2 (M3, затвор закрыт) → R3: MHICTRL = 0x2 (целиком) → бит RESET снят ≤ 24 мс (опрос 10 мс) → BHI INTVEC = 0 → регистры → 10 с тишины «AfterR3», регистры и BHI через 5 с.
6. Сразу ap-check Tail → build\ap-0.7.0.59.log; снова ping и ssh → отчёт. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте.
7. Успех: M7R3 Done, ResetMs ≤ 24, SysErr 0, нет FFFFFFFF; «AfterR3» RegionsChanged 0, CtrlNew 0; M7R2Gate BlockedAfterM3 0, AllowedR3 2; R1/R2 и прежнее без изменений.
8. Стоп (сырые значения, дальше ничего не писать, без повторов): ResetTimeout, SysErr, MmioLost (FFFFFFFF). Отчёт build\mhi-0.7.0.59-m7-8.md.
9. После прогона состояние чипа только записываем; DMA удержан — обесточивание обязательно.
