# Точка Ubuntu: проверка после прогона 0.7.0.50, 12.12.2026 (вывод — build/ap-check.txt)

- Причина отказа найдена в ~/ap.log (запуск hostapd 14:25:48, конфиг /run/gtk-test-ap.QrRYrJ/hostapd.conf):
  наша карта XX:XX:XX:XX:XX:XX, auth и assoc OK (aid 1), M1 ×4 с ack=1, M2 ×4 приняты (key_info 0x10a, key_data 22),
  на каждый — «WPA: invalid MIC in msg 2/4 of 4-Way Handshake», затем EAPOL-Key timeout и deauth reason 15.
  Значит, PMK карты ≠ PMK точки: пароль в wpa-key.ps1 -Set и в конфиге точки разные (RSN, SSID, канал совпадают).
- Сейчас (16:30) hostapd и dnsmasq не запущены. Конфиг лежал во временном /run/gtk-test-ap.*/ и удалён при остановке,
  поэтому канал, ширину, rekey, PSK-режим и пароль по конфигу проверить нельзя. ~/start-ap.sh нет.
- По журналу: канал 5220 (freq в RX-кадрах), rekey GTK ровно раз в 60 с, pairwise_ciphers=0x10 (CCMP), «Searching a PSK» —
  режим PSK. ieee80211w и ширину журнал не показывает.
- Журнал пишется в файл (hostapd -t, отметки «=== AP test»); куда идут stdout/stderr живого процесса — проверить при запуске точки.
- Часы ноутбука шли на 3 ч вперёд, к 16:30 исправились: время журнала 14:28 = наш прогон 14:27 по ПК.
- Скрипт доработан: ищет конфиг по журналу, start-ap/gtk-test-ap в /home,/media,/run,/tmp…, режим Tail — только 4-way, rekey, deauth.

## Пункт 2 плана повтора, проверка 16:43 (точка запущена 13:40:26 UTC, /run/gtk-test-ap.tLLjjS)
- sudo -n работает; конфиг прочитан. wpa_passphrase: MATCHES (<redacted>), wpa_psk 0, CR 0.
- hostapd 16100 и dnsmasq 16087 живы; iw: AP Xiaomi_11, channel 44 (5220), width 40 MHz, center1 5230.
- wpa_group_rekey: первая смена GTK через 61 с после старта (по журналу); значение в конфиге не выведено — ошибка
  в ap-check.sh (grep читал файл без sudo), исправлено. Также не выведены wpa_key_mgmt, rsn_pairwise, ieee80211w.
- Вывод hostapd: start-ap.sh (/cdrom/Wi-Fi-AP) запускает `hostapd -t -d … 2>&1 | tee -a ~/ap.log` на переднем плане —
  весь отладочный поток идёт и в терминал; вероятная причина зависания консоли. Предложение (не сделано):
  `hostapd -t -d "$runtime/hostapd.conf" >>"$log" 2>&1` и смотреть журнал через `tail`/ap-check.

## Повторная проверка 16:45 (после исправления ap-check.sh)
sudo -n available. Конфиг: channel=44, ht_capab=[HT40+], hw_mode=a, ieee80211n=1, wmm_enabled=1, wpa=2,
wpa_key_mgmt=WPA-PSK, rsn_pairwise=CCMP, ieee80211w=0, wpa_group_rekey=60, country_code=RU; wpa_passphrase MATCHES.
hostapd 16100 / dnsmasq 16087 те же (точка не перезапускалась, хвост «перед gate» 16:41 действителен).
Не выполнено одно условие плана: вывод hostapd идёт через `| tee` и в терминал, не только в файл.
Решение владельца 12.12: вывод hostapd в терминал (tee) принят, start-ap.sh не меняем. Пункт 2 плана закрыт; прогон — позже, по отдельному подтверждению.

## Перезапуск из ~/start-ap.sh, 12.12 16:51 (tools/ap-check.ps1 -Mode Restart; build/ap-restart.txt)
- ~/start-ap.sh = /cdrom/Wi-Fi-AP/start-ap.sh, отличие одно (строка 102): `hostapd … >>"$log" 2>&1` вместо `| tee -a`.
  Пароля в скрипте нет. Копия: build/ap/start-ap.sh. Остальные файлы папки (debs, SHA256SUMS, hostapd.conf и др.) —
  ссылками в ~ на /cdrom, не копиями (16:50 первая попытка без SHA256SUMS не стартовала, интерфейс не трогался).
- Точка поднялась за 6 с (AP-ENABLED), hostapd 17487 / dnsmasq 17474, конфиг /run/gtk-test-ap.MlFVMr.
- ap-check: channel=44, HT40+, iw — 5220 МГц, width 40 MHz; WPA-PSK, CCMP, ieee80211w=0, wpa_group_rekey=60;
  пароль MATCHES; stdout/stderr hostapd -> /home/ubuntu/ap.log (только файл). Хвост «перед gate» дописан в
  build/ap-0.7.0.50-2.log. Live-сессия забудет ~/start-ap.sh при перезагрузке: восстанавливать тем же -Mode Restart.
