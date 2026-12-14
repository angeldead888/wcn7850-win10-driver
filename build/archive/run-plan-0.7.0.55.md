# План прогона 0.7.0.55 (M7-5), подтверждён владельцем, выполнен 13.12 11:39 — ПРОЙДЕН

1. Владелец полностью обесточивает ПК (DMA удержан с 11:11 13.12), включает. Сверить package-0.7.0.55.txt и подписи.
2. Только чтение: маркер; «Ethernet 4» не на ICS, маршрут по умолчанию не через неё; `ping 192.168.137.2` и `ssh BatchMode` → отчёт.
3. Точка: `ap-check Check` по ключу (MATCHES, 44, HT40, CCMP, rekey 60); не поднята — сказать владельцу. `wpa-key.ps1 -Check`.
4. `run-m3b.ps1 -Version 0.7.0.55 -Stage m7-5 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300`, один раз; oem — в отчёт (ожидается oem81).
5. После AUTHORIZE на ADDBA точки: UPDATE_RX_QUEUE {окно, SSN} ≤ 1 с → REORDER_QUEUE_SETUP → ADDBA Response (slot 1, desc 3) → ACK.
6. Сразу `ap-check Tail` → build\ap-0.7.0.55.log (сессия RX BA у станции); снова ping и ssh → отчёт.
7. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте; BaSession/AddbaRepeat/M7BaStop/Reo*/M7* — Select-String по XML.
8. Успех: AddbaResp ACK, статус 0; ADDBA/DELBA от точки больше нет; REO Success; ping ≥ 297/300, без пиков > 100 мс; PnCheckFailed 0, DropReplay 0, 2k-jump 0; ≥ 4 GTK; M7Disconnect как раньше; SYS_ERR 0.
9. Стоп (сырые байты, без повторов): ReoBaFailed, AddbaNoAck/NoCompl/SendFailed, DelbaAfterResp, AddbaRepeat. Отчёт build\mhi-0.7.0.55-m7-5.md.
