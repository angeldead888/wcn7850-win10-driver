# M8-1 · 0.7.0.67 / oem92.inf · 14.12.2026
**Обязательные критерии выполнены.** В M7-11b было 24 164 отказа NBL, здесь 0. Цель отношения скоростей достигнута в фазе 3, в фазе 4 с параллельным ping — ниже 0,8. По уточнению ревьюера это не провал. На ревью, без повторов и WARM.

## Условия и запуск
- Владелец подтвердил холодный старт без ВМ, vmware-vmx 0. До установки oem91.inf, код 10, маркер пуст, StopOnShutdown по умолчанию 1, WpaKey и LinkWindowSec отсутствовали. Семь хешей и подписи SYS/CAT совпали. Быстрый запуск и гибернация выключены, testsigning включён. ICS Ethernet 3 → Ethernet, Ethernet 4 вне ICS и без маршрута по умолчанию.
- wpa-key -Check rc=0, [AP Check](ap-check-0.7.0.67-m8-1-134005.txt) MATCHES, канал 44 HT40+, CCMP, rekey 60 с. Python 3 доступен, временного файла нет. Один запуск владельцем по [плану](run-plan-0.7.0.67.md), окно 2100 с, ожидание 2200 с, WPA, профиль m7-11.
- [Консоль](wdi-0.7.0.67-m8-1-manual-console.log). Gate 0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0, oem92.inf. Холодный M7Param 2100, NdisInitialize успешен. M5cTxBlock 1 046 528 байт по 0x81864000, OverlapOrBadAddress=0.

## Нагрузка
[Журнал фаз и обе стороны SHA-256](wdi-0.7.0.67-m8-1-manual-load.txt). Ethernet 4, ifIndex 11, 192.0.2.13 → 192.0.2.74 по 192.0.2.0/24. По 100 000 000 байт на передачу, все четыре пары хешей совпали. Скорость по времени операции SSH, Мбит/с = 800000 / мс. Это прикладная скорость, включая накладные расходы операции.

| Фаза | Ответы | RTT мин/среднее/макс, мс по ping | Вниз, мс и Мбит/с | Вверх, мс и Мбит/с | Вверх / вниз |
|---|---:|---:|---:|---:|---:|
| 1 · 32 байта | 300/300 | 2 / 15 / 30 | — | — | — |
| 2 · 1472 с DF | 300/300 | 2 / 14 / 30 | — | — | — |
| 3 · SSH | — | — | 6034 · 132,58 | 6858 · 116,65 | 0,880 |
| 4 · SSH и ping | 300/300 | 2 / 16 / 75 | 5447 · 146,87 | 7946 · 100,68 | 0,686 |

Пиков >100 мс нет. Максимум 75 мс в 13:51:34.830 пришёлся на передачу вверх в фазе 4. Вопрос о 110 мс на телефоне остаётся открытым.

## TX и гипотеза о скорости
- [M7Load](wdi-0.7.0.67-m8-1-manual-load.csv), 34 промежуточных и один Final=1 на 2 100 029 мс. TxDiscards=TxNoSlot=TxQueueFull=TxOversize=0, счётчик Windows также 0. TxQueueDepth=0 в Final. TxQueued=60700 NBL, TxQueueMax=615 из 1024, TxQueueWaitMaxMs=79, TxReserveUsed=0. TclMax=507, TclBadPointer=0, Ce2Max=8.
- TxSent=WbmCompleted=TxOk=325847, TxInFlight=TxBad=TxMec=TxErrors=0, TxMaxMs=58, TX 227361564 байта. RX 154597 MPDU, 211965015 байт. Максимальная разница TxSent − WbmCompleted в промежуточных снимках 0, между снимками были кадры в работе.
- Обе пары SSH попали между 13:51:01.911 и 13:52:01.912. За этот интервал TclMax вырос с 16 до 507, TxQueued с 0 до 60700, TxQueueMax с 0 до 615. Пул данных достиг предела 511 − 4, FIFO приняла всплеск. Предел всего кольца TCL не достигнут.
- Гипотеза для фазы 4 — при насыщении 507 слотов темп возврата слотов через WBM ограничивал подачу новых кадров. Рост задержки ping совместим с ожиданием в очереди. Максимумы накопительные, их нельзя отнести только к фазе 4 или складывать. Относительно фазы 3 время вверх выросло на 1088 мс, вниз сократилось на 587 мс. Вклад радио, SSH и обработки на точке не разделён. Для проверки нужны раздельные по фазам время занятости пула, темп WBM и ожидание FIFO. Код не менялся.

## Регрессия и завершение
- [Сводка](wdi-0.7.0.67-m8-1-manual-summary.txt), [события](wdi-0.7.0.67-m8-1-manual-stages.txt). ETW 4905 событий, Lost 0. M6Stop KeysOk, Success=1. RekeyInstalled=RekeyAnswered=35, повторов и чужих INSTALL_KEY 0. M6Forget KeyWipes=37, KeyWipeMaxUs=674, принудительных 0, остатка нет.
- DropReplay, PnDropped, PnDropReplay/Format/Off/NoKey, PnCheckFailed, SYS_ERR, ReoErrors, ReoPushErrors, ReoBadHead, WbmErrors — 0. REO PN Success 16. PnCandidates=727 против 0 в M7-11b, все в интервале нагрузки. PnCandOtherRing=727, из них Retry=36, Unexplained=0. Это наблюдения старшего PN на другом кольце для QoS unicast, проверяемого REO. Счётчики пересекаются. См. src/wdi_miniport.c:2676–2684 и src/rx_pn.c:52,82.
- RefillInitial=4095. Максимум RefillIssued − RefillReturned в 34 снимках 0. В Final обе величины 155126, RefillShortage=0. WmiMin=0, WmiWaitOver1s=0, максимум 16 мс по 91 WmiCreditWait.
- Один ADDBA TID 0 по MgmtRx, Accept Ok, окно 64, ответ подтверждён, DELBA 0. В 14:16:01.950 M7StopSummary Done за 11847 мкс, Reason=3, DeauthCompl=1, статус 0. PeerUnmap, PeerDeleteResp и VdevStopped получены. StopStepTimeout 0, Park в 14:16:01.951. M5cStop.Success=0 соответствует штатному KeysOk, этот старый флаг требует Cancelled.
- [AP Tail](ap-0.7.0.67-m8-1.log), BatchMode rc=0. AP-STA-CONNECTED, pairwise handshake, 35 group key handshake completed, deauth станции reason_code=3, AP-STA-DISCONNECTED, «not associated STA» 0. /tmp/wcn-load.bin отсутствует, включая симлинк. PMK в трассе нет по проверке скрипта. Проверено отсутствие WpaKey и LinkWindowSec, маркер пуст и на месте. После прогона обесточивание владельцем.
