# План прогона 0.7.0.49 (правила PN после peers-review)
1. Владелец: точка «Xiaomi_11» включена (WPA2, 5220 МГц HT40, пароль прежний); обесточить ПК (DMA удержан с прогона 0.7.0.48, 10:41 12.12) и включить.
2. После явного подтверждения, один раз: `run-m3b.ps1 -Version 0.7.0.49 -WaitSeconds 240 -Wpa -PingTarget gateway -PingCount 100`.
3. Gate: C0000021, EE 0, BhiTransfer 2, DmaRetained 0. PMK — после gate, до снятия маркера; иначе стоп, маркер не снят.
4. Ход как у 0.7.0.48, но связь держится 180 с после AUTHORIZE: 4-way → PTK → GTK → link up → DHCP → один `ping -S <адрес> -n 100 <шлюз>`.
5. Успех: DropReplay 0 (только multicast), ping ≥ 95/100, каждый unicast-кандидат (M6PnDrop) объяснён: Retry или LastReoRing ≠ ReoRing (PnCandUnexplained 0).
6. Порядок PN снова определяется по росту (ожидается LE); M6PnOff или Order=None — стоп 5a, кадры не отбрасываются.
7. Стопы этапа — как у 0.7.0.48: TxRefused, TxStuck, SYS_ERR, BadDecrypt, UnknownFormat. R0 после link down — как в 0.7.0.48.
8. Поиск PMK в ETL и XML: «нет» — читаю трассу; «ЕСТЬ» — скрипт удаляет её, стоп. Потом обесточить, до этого не усыплять.
9. Отчёт: build/mhi-0.7.0.49-m6-5a.md (M6PnDrop по каждому кандидату, счётчики M6Stop, ping).
