# H2 · 0.7.0.65 / oem90.inf · 13.12.2026
**Регрессия H1 и WARM-3 пройдены по критериям плана.** Один подтверждённый холодный запуск по [плану](run-plan-0.7.0.65.md). Повторный запуск запрещён.

## До gate
- Холодная загрузка 23:36:55. ПК, карта 17CB:1107/105B:E0F7 на bus 5 dev 0, oem89.inf 0.7.0.64, код 10. Родитель 1022:43F5 на bus 4 dev 5, код 0. Маркер пустой на месте, WpaKey и M7Stop отсутствуют. StopOnShutdown не задан, ожидается 1.
- SHA-256 по [пакету](package-0.7.0.65.txt) совпали 7/7. SYS и CAT Valid, сертификат совпал. В хранилище версии 65 и файлов этапа h2 не было. Testsigning Yes, быстрый запуск и гибернация выключены.
- ICS Ethernet 3 → Ethernet, маршрут по умолчанию через Ethernet 3, Ethernet 4 вне ICS. wpa-key -Check успешно. [AP Check](ap-check-0.7.0.65-h2.txt) SSH rc=0, MATCHES, канал 44, HT40+, ширина 40 МГц, CCMP, rekey 60 с.
- [run-m3b](run-out-0.7.0.65-h2.txt) по п.4 плана, gate подтверждён, InitialEe=0, Status=0xC0000021, DmaRetained=0, установлен oem90.inf. DHCP 192.0.2.13/24, шлюз 192.0.2.74.

## Регрессия H1
[Выборка](h2-window-0.7.0.65.txt), [сводка](wdi-0.7.0.65-h2-manual-summary.txt), [снимок до](warm-h2-pre.txt).
- M7StopParam StopOnShutdown=1, Found=0. Ping 300/300, KeysOk, GTK Installed=Answered=6, BA принят без повторов (TID 0, окно 64). REO 19 статусов, ReoUnexpected, ReoHpBad, ReoNotExpected и SysErrEvents по 0. PnCheckFailed, DropReplay, PnDropNoKey/Format/Off и KeyEventsForeign по 0.
- M6KeyWipe Count 1–8, SendToWipeUs по порядку 61, 17, 36, 69, 77, 59, 50, 75. KeyWipes=8, KeyWipeMaxUs=77, KeyWipesForced=0, KeyFrameLeft=0.
- StopStepTimeout 0. M7Disconnect Done 12477 мкс. Park 23:45:13.702. M7StopAsk не ожидается, ETW к ShutdownEx закрыт.
- Скрипт rc=0. ETW Lost 0, PMK в трассе нет, WpaKey отсутствует, маркер на месте. До перезагрузки 23:46:07 карта и порт код 0, WHEA/BugCheck 0.

## WARM-3 после H2
Владелец перезагрузил ПК без обесточивания. [Системные события и снимок после](warm-h2-post.txt), время ПК (Москва).

| Событие | Время | От M7Park |
|---|---|---|
| M7Park | 23:45:13.702 | 0 |
| User32 1074, запрос перезагрузки | 23:46:46.598 | 92,896 с |
| EventLog 6006 | 23:46:48.637 | 94,935 с |
| Kernel-Power 109 | 23:46:53.636 | 99,934 с |
| Загрузка по LastBootUpTime | 23:47:16.500 | 122,798 с |

- Снимок 23:50:24–25. Карта сохранила тот же PCI Instance ID, bus 5 dev 0, oem90.inf / 0.7.0.65. Код 10 ожидаем при установленном маркере. Родитель 1022:43F5 на bus 4 dev 5 fn 0, код 0.
- С 23:36:55 по снимок нет WHEA, BugCheck, Kernel-Power 41 или ошибок PCI. Маркер остался, WpaKey отсутствует.
- Ключа M7Stop нет. Точный IdleMs до запроса ShutdownEx недоступен. Ориентир до Kernel-Power 109 — 99 934 мс. M7StopAsk после закрытия ETW не ожидается. Прямых данных о шагах R1–R4 нет. Критерий WARM-3 выполнен по состоянию карты, порта и системного журнала.

## Точка после перезагрузки
Ноутбук 192.168.137.2 — ping 2/2, SSH BatchMode rc=0. [ap-check -Mode Tail](ap-0.7.0.65-h2.log) по ключу, rc=0, 299 строк, без запроса пароля. Номера строк ниже относятся к локальному файлу Tail.
- 153 и 156 — AP-STA-CONNECTED и pairwise key handshake completed.
- 173, 191, 209, 227, 245, 266 — шесть group key handshake completed. Совпадает с RekeyInstalled = RekeyAnswered = 6.
- 269, 271–272 — RX DEAUTH от XX:XX:XX:XX:XX:XX, reason_code=3, AP-STA-DISCONNECTED. В выборке после отключения нет «not associated STA».
- Время от подключения до DEAUTH по AP — 330,033 с. По ETW LinkUpMs=330036.

Повторного запуска не было. Следующее действие владельца — полностью выключить и обесточить ПК. Отчёт готов для ревью.
