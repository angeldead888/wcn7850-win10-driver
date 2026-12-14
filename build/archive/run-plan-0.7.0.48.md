# План прогона 0.7.0.48 (M6 шаг 5a + D5b R0)
1. Владелец: точка «Xiaomi_11» включена (WPA2, 5220 МГц HT40, пароль прежний); обесточить ПК (DMA удержан с 02:13 12.12) и включить.
2. После явного подтверждения, один раз: `run-m3b.ps1 -Version 0.7.0.48 -WaitSeconds 180 -Wpa -PingTarget gateway`.
3. Gate: C0000021, EE 0, BhiTransfer 2, DmaRetained 0. PMK — после gate, до снятия маркера; иначе стоп, маркер не снят.
4. Ход как у 0.7.0.47: 4-way → PTK → GTK → AUTHORIZE → link up 120 с → DHCP → один `ping -S <адрес> -n 20 <шлюз>`.
5. Успех: DropReplay 0, ping ≥ 18/20, M6PnOrder = LE или BE, PN растёт по PTK и GTK (M6Pn, PnLastPtk/Gtk1), R0: Failed 0, без FFFFFFFF.
6. «Стоп 5a» (M6PnOff или Order=None): кадры не отбрасываются, прогон идёт до конца; отчёт с сырыми байтами, без повтора.
7. Стопы этапа — как у 0.7.0.47: TxRefused, TxStuck, SYS_ERR, BadDecrypt, UnknownFormat.
8. R0 — только чтение после link down; BHIe ≠ 0x224 — отметить в отчёте (для D5b это стоп).
9. Поиск PMK в ETL и XML: «нет» — читаю трассу; «ЕСТЬ» — скрипт удаляет её, стоп. Потом обесточить, до этого не усыплять.
