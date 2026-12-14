# План прогона 0.7.0.56 (M7-6, D5b R1), подтверждён владельцем, выполнен 13.12 12:23 — ПРОЙДЕН

1. Владелец полностью обесточивает ПК (DMA удержан с 11:40 13.12), включает. Сверить package-0.7.0.56.txt и подписи.
2. Только чтение: маркер; «Ethernet 4» не на ICS, маршрут по умолчанию не через неё; `ping 192.168.137.2` и `ssh BatchMode` → отчёт.
3. Точка: `ap-check Check` по ключу (MATCHES, 44, HT40, CCMP, rekey 60); не поднята — сказать владельцу. `wpa-key.ps1 -Check`.
4. `run-m3b.ps1 -Version 0.7.0.56 -Stage m7-6 -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`, один раз; oem — в отчёт (ожидается oem82). **380 вместо 360:** R1 и 10 с тишины добавляют ~12 с, в 0.7.0.55 конец этапа был на ~338 с из 360.
5. После M7Disconnect: регистры → WLAN_MODE OFF ≤ 1 с → quiescing → force wake → STOP 20, 21 ≤ 5 с каждый → event rings → регистры → 10 с тишины, MHISTATUS/EE через 5 с.
6. Сразу `ap-check Tail` → build\ap-0.7.0.56.log; снова ping и ssh → отчёт. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте.
7. Успех: ответ QMI OFF (или тайм-аут в M7R1); Stop20/21 код 1; SYS_ERR 0 за 5 с (SysErrFree5s), MHISTATUS без SYSERR; ping ≥ 297/300, GTK ≥ 4, BA принят, M7Disconnect Done.
8. Стоп (сырые значения, дальше ничего не писать, без повторов): SysErr, StopFailed/StopTimeout, MmioLost (FFFFFFFF). Отчёт build\mhi-0.7.0.56-m7-6.md.
9. После прогона чип остаётся в M0 (M3 и RESET не делаются), DMA удержан: обесточивание обязательно и при успехе.
