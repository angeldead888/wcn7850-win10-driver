# План прогона 0.7.0.51 (M7-1), ждёт подтверждения владельца

1. Владелец полностью обесточивает ПК (DMA удержан с 17:06 12.12), затем включает.
2. Только чтение: маркер на месте; «Ethernet 4» не привязан к ICS, маршрут по умолчанию не через него.
3. `tools\ap-check.ps1 -Mode Check` (пароль ubuntu вводит владелец): MATCHES, канал 44, 40 МГц.
4. Владелец в своём окне: `wpa-key.ps1` (PMK в DPAPI).
5. `run-m3b.ps1 -Version 0.7.0.51 -Stage m7-1 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300` — новый пакет (не в хранилище), gate, холодный старт.
6. `tools\ap-check.ps1 -Mode Tail` (хвост пишется в build\ap-0.7.0.50-2.log — путь зашит в скрипте).
7. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте; ReoRingProbe / ReoStatusRaw / BaAction — Select-String по XML.
8. Успех: gate как прежде, 4×ReoRingProbe AllZero, ReoStatuses 0, ping ≥ 297/300, ≥ 4 смен GTK, DropReplay 0, SYS_ERR 0.
9. Стоп: ненулевой указатель REO до ping (DpInit/PeerAssoc), SYS_ERR, отказ ключа. Отчёт — build\mhi-0.7.0.51-m7-1.md.
