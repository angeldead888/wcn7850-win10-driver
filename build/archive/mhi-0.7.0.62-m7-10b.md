# M7-10b (0.7.0.62 / oem87, -SkipInstall) — СТОП: в трассе выключения нет M7StopAsk (13.12.2026)

1. AutoLogger `WcnShutdown` (значения — [autologger-wcnshutdown-0.7.0.62b.txt](autologger-wcnshutdown-0.7.0.62b.txt)): Start=1, BufferSize 64, Min/Max 64/84, FlushTimer 1, MaxFileSize 0, провайдер {4ABDEF0D-…} 0xFF / все ключевые слова. Создан около 19:22 с согласия владельца, удалён 19:37 (сессий Wcn нет).
2. Обесточивание → загрузка 19:26:41; сессия с 19:26:41.868, Status 0, Running. Предусловия: маркер, код 10 (oem87), ICS/маршрут, wpa-key, ap-check (MATCHES, 44, 40 МГц).
3. Прогон -Stage m7-10b: ping 300/300; 19:33:27.865 M7StopArmed (KeysOk, Link 1, Disconnected 1, Parkable 1), 19:33:27.866 M7Park. PMK нет, WpaKey удалён, маркер на месте. Конец скрипта 19:34:14; Start=0 в 19:34:21; снимок «до» — карта OK.
4. Перезагрузка: 1074 19:34:32.124, 6006 19:34:34.121, Kernel-Power 109 19:34:37.293, Kernel-General 13 19:34:37.957; **сессия ETW закрыта 19:34:37.986** (EndTime заголовка), загрузка 19:34:59.
5. etl 35 МБ: 535 буферов, 5012 событий, потерь 0; последнее событие драйвера — M7Park 19:33:27.866. **M7StopAsk, M7StopChip, M7R1..R4, M7R2Gate нет.**
6. После загрузки: карта и порт на месте, карта код 10 (oem87), порт OK; WHEA 0, BugCheck 0, Kernel-Power 41 нет; ключа M7Stop нет. PMK в etl и xml нет.
7. Вывод: до закрытия ETW (37.986, сразу после Kernel-General 13) ShutdownEx драйвера не вызывался. Вызван ли он позже — ETW
   и реестр этого не показывают: обе записи могли закрыться раньше, чем NDIS вызывает ShutdownEx.
8. Ключ M7Stop отсутствует и в M7-10, и в M7-10b, то есть WcnStopAsk не оставил следа ни разу.
9. По заданию: M7StopAsk нет вовсе — стоп, вопрос ревьюеру. Код не менялся.
10. Трассы: shutdown-m7-10b.etl/.xml, wdi-0.7.0.62-m7-10b-skipinstall-*, run-0.7.0.62b-out.txt; снимки warm-3b-pre/post.txt. Дальше — обесточивание.
