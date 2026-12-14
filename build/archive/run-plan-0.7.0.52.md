# План прогона 0.7.0.52 (M7-2), ждёт подтверждения владельца

1. Владелец полностью обесточивает ПК (DMA удержан с 18:00 12.12), затем включает.
2. Только чтение: маркер на месте; «Ethernet 4» не привязан к ICS, маршрут по умолчанию не через него; SSH по ключу.
3. `ap-check Check` (по ключу, как в M7-1; иначе пароль ubuntu вводит владелец): MATCHES, канал 44, 40 МГц, rekey 60.
4. `wpa-key.ps1 -Check`; ключа нет — владелец в своём окне вводит пароль Wi-Fi (`wpa-key.ps1`).
5. `run-m3b.ps1 -Version 0.7.0.52 -Stage m7-2 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300` — новый пакет, gate, холодный старт.
6. `ap-check Tail` → build\ap-0.7.0.52.log. После: PMK нет в трассе, `WpaKey` удалён, маркер на месте; Reo*/RxDecrypt1 — Select-String по XML.
7. Успех: ReoCmdResult Success ≤ 1 с, номер 1, тег 0x11D, длина 104, NumMpdu ≈ RxTid0Mpdu, SYS_ERR 0, ping ≥ 297/300, ≥ 4 смен GTK, DropReplay 0.
8. Стоп (без повторов, сырые байты в ETW): ReoNotZero/ReoBadAddr (команда не уходит), ReoNoStatus, ReoFailed, ReoUnexpected, SYS_ERR, отказ ключа.
9. Отчёт build\mhi-0.7.0.52-m7-2.md: + время пика ping против RekeyInstalled, какие кадры дали Decrypt1.
