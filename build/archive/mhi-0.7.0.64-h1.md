# H1 · 0.7.0.64 · 13.12.2026 · oem89.inf
Один подтверждённый холодный прогон. Все измеримые критерии драйвера выполнены. **H1 принят** после дополнительной сверки AP по ключу, см. ниже. Повторов нет.

## До gate
- Владелец подтвердил холодный старт и один запуск. PCI 17CB:1107 / 105B:E0F7, oem88.inf 0.7.0.63, код 10, маркер есть. Версии 0.7.0.64 в хранилище не обнаружено.
- [Пакет](package-0.7.0.64.txt) — SHA-256 совпали 7/7, SYS и CAT Valid, отпечатки совпали.
- ICS Ethernet 3 → Ethernet. Ethernet 4 вне ICS, маршрут по умолчанию через Ethernet 3.
- [Check](ap-check-0.7.0.64-h1.txt) SSH rc=0, MATCHES, канал 44, HT40+, 40 МГц, CCMP, rekey 60 с. wpa-key -Check rc=0.
- Команда по [плану](run-plan-0.7.0.64.md), п. 4. [Вывод](run-out-0.7.0.64-h1.txt) — установлен oem89.inf, gate подтверждён, rc=0.

## Результаты
[Сводка](wdi-0.7.0.64-h1-manual-summary.txt), выборка Select-String по M6Stop, M5cStop, M6Forget из wdi-0.7.0.64-h1-manual-stages.txt. ETW Lost 0.
- DHCP 192.0.2.13/24 → шлюз 192.0.2.74, ping 300/300, unicast TX +328 / RX +317, TX отбросы и ошибки 0.
- 4-way KeysOk, M1/M2TxOk/M3Accepted/M4TxOk по 1, LinkUpMs 330030. RekeyTaken = RekeyInstalled = RekeyAnswered = 6, Repeated = Unanswered = 0. INSTALL_KEY KeyEventsForeign 0.
- 22:24:51.455 единственный AddbaReq TID 0, 22:24:51.477 Accept Ok, окно 64, REO Success, повторов в ETW нет.
- M5cStop PnCheckFailed 0. M6Stop PnDropReplay 0 (имя в ETW DropReplay, инкремент при WcnPnReplay), PnDropFormat 0, PnDropOff 0, PnDropNoKey 0, PnDropped 0. PnOkUnicast 327, PnOkGroup 144.
- M7Disconnect — M7StopSummary Done 22:30:21.452, 11426 мкс, DeauthStatus 0, PeerUnmap/PeerDeleteResp/VdevStopped по 1. M7Park Disconnected 1. SysErrEvents 0.
- CE — M6Forget 22:30:21.4539865, KeyFrameLeft 0, KeyWipesForced 0. Это время итоговой проверки. Отдельных времён и счётчика штатных стираний в M6KeyFrameWipe нет, задержку от CE TX completion измерить нельзя.

## После окна
PMK в трассе нет, WpaKey отсутствует, маркер на месте. Ноутбук 192.168.137.2 — ping 2/2, SSH BatchMode rc=0.
Первоначальная попытка Tail — запрос пароля, Ctrl+C, ssh rc=255, 0 строк. tools/ap-check.ps1:47 и diff:1708 задают BatchMode только для Check, для Tail задан PubkeyAuthentication=no. Пароль не вводился, обхода и повторов не было. На этом шаге подтверждения AP ещё не было.
Обесточивание выполняет владелец.

## Дополнение — H1 принят
По заданию ревьюера SSH BatchMode rc=0. [Последние 300 строк](ap-0.7.0.64-h1.log) уже после окна (с 1797190440, чувствительные строки скрыты). [Выборка событий из того же ap.log](ap-0.7.0.64-h1-events.log), последние 12 строк — AP-STA-CONNECTED XX:XX:XX:XX:XX:XX в 1797189894.502313, 6 × group key handshake completed (1797189900…1797190200), RX DEAUTH от станции, reason_code=3 в 1797190224.526412. После нет «not associated STA». Длительность 330,024 с согласуется с ETW. Повторного прогона не было.
