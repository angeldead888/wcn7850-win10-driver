# План повтора 0.7.0.50 (M6 шаг 5b) — после подтверждения владельца, один раз
1. Владелец: поднять точку (5220 HT40, rekey 60, PMF выкл.), проверить телефоном, отключить телефон; `wpa-key.ps1 -Set` тем же паролем, что в конфиге.
2. Владелец: `tools\ap-check.ps1` при работающей точке → build\ap-check.txt; я проверяю: hostapd жив, channel=44, HT40, wpa_group_rekey=60, WPA-PSK, CCMP, ieee80211w=0, пароль MATCHES, stdout/stderr hostapd — в файл. Иначе стоп.
3. Владелец: `tools\ap-check.ps1 -Mode Tail -Label "перед gate"` → build\ap-0.7.0.50-2.log.
4. Предусловия: ПК обесточен, холодная загрузка, код 10, Hiberboot 0, администратор.
5. `run-m3b.ps1 -Version 0.7.0.50 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 250`, один раз.
6. Владелец: `tools\ap-check.ps1 -Mode Tail -Label "после прогона"` → тот же build\ap-0.7.0.50-2.log.
7. Успех: KeysOk, ≥ 4 смен (RekeyInstalled/Answered ≥ 4; в ap.log на каждую — group 2/2 принят), M6RekeyKey Status 0, M6RekeyPn по новому KeyId, DropReplay 0, ping ≥ 245/250.
8. Стоп: invalid MIC в 2/4 (пароль), deauth, статус ключа ≠ 0, SYS_ERR, RekeyFailed. Без повторов.
9. После: PMK в трассе — нет; маркер на месте, WpaKey удалён, Problem NONE; DMA удержан до обесточивания.
