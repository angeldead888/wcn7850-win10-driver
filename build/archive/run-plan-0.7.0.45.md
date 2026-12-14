# План прогона 0.7.0.45 (M6 шаг 2)
1. Владелец, в своём окне, в папке WCN7850: `powershell -ExecutionPolicy Bypass -File .\wpa-key.ps1 -Set` (пароль точки «Xiaomi_11», дважды).
2. Владелец: точка включена, WPA2, 5220 МГц HT40; обесточить ПК и включить.
3. После явного подтверждения, один раз: `run-m3b.ps1 -Version 0.7.0.45 -WaitSeconds 90 -Wpa`.
4. Gate: C0000021, EE 0, BhiTransfer 2, DmaRetained 0. PMK передаётся после gate, до снятия маркера; иначе стоп, маркер не снят.
5. Успех: `M6Stop` HandshakeOk: M3 с MicOk 1 и RsnMatch 1, GTK 16 байт, M4TxOk 1, 10 с без повтора M3.
6. Нет M3 за 4 с (и ещё до 2 с на deauth): M2NotSent (статус в `M6Tx`), M2Rejected (причина deauth) или NoM3.
7. Другие стопы: M6Pmk Taken 0 (DMA не начат), M3BadMic, M3BadWrap, M3Refused, M4TxFailed, M3Repeated, DeauthBeforeM4/AfterM4, NoM1, TxStuck, SYS_ERR.
8. Поиск PMK в ETL, XML: «нет» — читаю трассу; «ЕСТЬ» — скрипт удаляет её, стоп.
9. Link down, ключи не ставятся. Не повторять. После прогона обесточить ПК, до этого не усыплять.
