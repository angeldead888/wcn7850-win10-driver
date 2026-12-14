# План прогона 0.7.0.54 (M7-4), подтверждён ревьюером с дополнениями 1–4 (13.12)

1. Владелец полностью обесточивает ПК (DMA удержан с 22:19 12.12), затем включает.
2. Только чтение: маркер на месте; «Ethernet 4» не привязан к ICS, маршрут по умолчанию не через него; `ping 192.168.137.2` и `ssh -o BatchMode=yes` → в отчёт.
3. `ap-check Check`: MATCHES, канал 44, 40 МГц, CCMP, rekey 60. `wpa-key.ps1 -Check`; нет ключа — пароль Wi-Fi вводит владелец.
4. `run-m3b.ps1 -Version 0.7.0.54 -Stage m7-4 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300` — новый пакет, gate.
5. После PTK: 16 × UPDATE_RX_QUEUE PN (TID 0..15) ≤ 1 с; после ping — GET_QUEUE_STATS TID 0 и 16; затем M7Disconnect как в M7-3.
6. Сразу `ap-check Tail` → build\ap-0.7.0.54.log; снова `ping 192.168.137.2` и `ssh BatchMode` → в отчёт.
7. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте; Reo*/ReoErrRaw/M7* — Select-String по XML.
8. Успех: 16 × Success; TID 0 PN ≠ 0 и = последний PN unicast хоста ±1; PnCheckFailed 0; DHCP, ping ≥ 297/300, ≥ 4 GTK, PnOkGroup растёт; DropReplay 0, кандидатов 0; M7Disconnect как в M7-3; SYS_ERR 0.
9. Стоп (без повторов, сырые байты): статус ≠ Success («ReoPnFailed»), ReoErrRaw группового кадра («ErrGroupFrame»), 100/1000 записей колец ошибок. Отчёт build\mhi-0.7.0.54-m7-4.md.

Дополнения ревьюера (13.12):
1. П.4 — запуск один раз; до запуска сверить package-0.7.0.54.txt и подписи; номер oem после установки — в отчёт (ожидается oem80).
2. П.3 — WpaKey удаляется после каждого прогона: нет ключа → пароль вводит владелец, `wpa-key.ps1` в своём окне.
3. П.8 — TID 16: PN ожидается 0. PN TID 0 — по младшим 48 битам (pn[0] + младшие 16 бит pn[1]) против последнего PN unicast хоста ±1.
4. П.6 — в отчёт: пики ping > 100 мс рядом с ADDBA/DELBA; счёт M7Tid0 по новому признаку QoS (mpdu_start).
