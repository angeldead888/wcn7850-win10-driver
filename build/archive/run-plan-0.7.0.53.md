# План прогона 0.7.0.53 (M7-3), ждёт подтверждения владельца

1. Владелец полностью обесточивает ПК (DMA удержан с 18:52 12.12), затем включает.
2. Только чтение: маркер на месте; «Ethernet 4» не привязан к ICS, маршрут по умолчанию не через него; SSH по ключу.
3. `ap-check Check`: MATCHES, канал 44, 40 МГц, CCMP, rekey 60. `wpa-key.ps1 -Check`; нет ключа — пароль Wi-Fi вводит владелец.
4. `run-m3b.ps1 -Version 0.7.0.53 -Stage m7-3 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300` — новый пакет, gate.
5. В конце окна 330 с — M7Disconnect: стоп данных, deauth 3, PEER_DELETE → UNMAP → DELETE_RESP, VDEV_DOWN, VDEV_STOP → STOPPED.
6. Сразу `ap-check Tail` → build\ap-0.7.0.53.log; через 2 мин ещё `ap-check Tail` → build\ap-0.7.0.53-2min.log.
7. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте; M7*/StopStepTimeout — Select-String по XML.
8. Успех: «deauthenticated» станции в ap.log, потом нет «not associated STA» / «group key handshake failed»; все M7Stop 0; UNMAP, DELETE_RESP, STOPPED есть; всего ≤ 9 с; ping ≥ 297/300; ≥ 4 GTK.
9. Стоп (без повторов, сырые байты): SYS_ERR; тайм-аут PEER_DELETE_RESP / VDEV_STOPPED. Отчёт build\mhi-0.7.0.53-m7-3.md.
