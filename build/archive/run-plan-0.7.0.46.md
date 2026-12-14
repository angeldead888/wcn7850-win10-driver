# План прогона 0.7.0.46 (M6 шаг 3)
1. Владелец: точка «Xiaomi_11» включена, WPA2, 5220 МГц HT40, пароль прежний (ключ уже сохранён); обесточить ПК и включить.
2. После явного подтверждения, один раз: `run-m3b.ps1 -Version 0.7.0.46 -WaitSeconds 150 -Wpa`.
3. Gate: C0000021, EE 0, BhiTransfer 2, DmaRetained 0. PMK — после gate, до снятия маркера; иначе стоп, маркер не снят.
4. Ход: M4 status 0 → PTK → событие → GTK (Key RSC из M3) → событие → AUTHORIZE → link up на 90 с. Send закрыт.
5. Успех: `M6Stop` KeysOk: оба статуса 0, 90 с без SYS_ERR и deauth, GroupUp ≥ 1. Смещение LLC — из `M6Protected`.
6. Стопы по ключам: PtkRefused, GtkRefused, NoPtkEvent/NoGtkEvent (3 с), KeyEventBad/Unexpected, KeyNoCredit.
7. Стопы по приёму: BadDecrypt (статус не 0 и не 1, через 200 мс после GTK), UnknownFormat; с сырым заголовком. NoMulticast — 90 с без кадров.
8. Прочее: DeauthAfterKeys (возможна смена GTK, Group1 > 0), DeauthAfterM4, стопы шага 2, TxStuck, SYS_ERR.
9. Поиск PMK в ETL и XML: «нет» — читаю трассу; «ЕСТЬ» — скрипт удаляет её, стоп. Не повторять; потом обесточить, до этого не усыплять.
