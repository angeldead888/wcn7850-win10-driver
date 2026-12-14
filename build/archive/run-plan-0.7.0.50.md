# План прогона 0.7.0.50 (M6 шаг 5b) — только после готовности точки и подтверждения владельца
1. Точка: SSID Xiaomi_11, тот же пароль, 5220 МГц HT40, WPA2-PSK CCMP, PMF выключен, wpa_group_rekey=60; телефон выключен.
2. Предусловия: ПК обесточен владельцем, холодная загрузка, код 10, Hiberboot 0, права администратора.
3. `run-m3b.ps1 -Version 0.7.0.50 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 250`, один раз (ping идёт всё окно 300 с).
4. Успех: M6Stop KeysOk, RekeyInstalled ≥ 4 и RekeyAnswered ≥ 4 без обрыва, M6RekeyKey Status 0, M6RekeyPn по новому
   KeyId есть (RekeyPnSeen > 0), DropReplay 0, ping ≥ 245/250.
5. Стоп (драйвер сам): deauth, статус INSTALL_KEY ≠ 0 (RekeyGtkRefused), SYS_ERR, RekeyFailed не пусто.
6. Разбор: M6RekeyG1/M6RekeyKey/M6Tx 12/M6RekeyPn, M6Stop, R0; PMK в трассе — «нет», иначе удалить трассу и стоп.
7. После: маркер на месте, WpaKey удалён, Problem NONE; DMA удержан до обесточивания.
