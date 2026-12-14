# Регрессия H1 · 0.7.0.64 · без правок кода
1. После ревью плана владелец подтверждает в чате обесточивание, холодную загрузку и разрешение на один прогон.
2. До gate только чтение — сверить SHA-256 всех 7 файлов с `build/package-0.7.0.64.txt`, проверить подписи SYS и CAT, наличие маркера, ICS Ethernet 3 → Ethernet, «Ethernet 4» вне ICS и без маршрута по умолчанию. После установки записать в отчёт фактический OEM INF (ожидается oem89.inf).
3. `tools\ap-check.ps1 -Mode Check` по ключу — MATCHES, канал 44, HT40+, CCMP, rekey 60 с. `wpa-key.ps1 -Check`. Любое несоответствие — стоп, спросить владельца.
4. Один раз за цикл питания — `.\run-m3b.ps1 -Version 0.7.0.64 -Stage h1 -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300`. Маркер снимает только скрипт.
5. Стоп при PnDropFormat > 0, ping < 290/300, сбое 4-way или неясном формате. Только разрешённые сырые байты без секретов, без повторов.
6. Успех — ping ≥ 297/300, RekeyInstalled = Answered ≥ 4, BA принят без повторов, PnCheckFailed = 0, M7Disconnect Done.
7. PnDropReplay = PnDropFormat = PnDropOff = 0, чужих INSTALL_KEY 0. Указать число PnDropNoKey, счётчик и время стирания CE-копии ключа.
8. После окна проверить отсутствие PMK в трассе, удаление WpaKey и наличие маркера. Ping и SSH BatchMode к ubuntu@192.168.137.2, `tools\ap-check.ps1 -Mode Tail -Out build\ap-0.7.0.64-h1.log` только по ключу (BatchMode). Запрос пароля — стоп без ввода, зафиксировать в отчёте.
9. Владелец обесточивает ПК после проверок. Отчёт с хвостом ap.log — `build\mhi-0.7.0.64-h1.md`. Трассы — только *-summary.txt и Select-String с ограничением в 30 строк.
