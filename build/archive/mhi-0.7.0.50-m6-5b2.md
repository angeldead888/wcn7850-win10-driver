# Повтор 0.7.0.50 (M6 шаг 5b, смена GTK), 12.12.2026 17:06 — шаг 5b пройден

Точка: Ubuntu, ~/start-ap.sh (вывод hostapd только в файл), ap-check 16:51: пароль MATCHES, канал 44, 40 МГц, WPA-PSK, CCMP,
ieee80211w=0, wpa_group_rekey=60. Перед gate: ICS — Ethernet 3 (198.51.100.100/24) → Ethernet (192.168.137.1); Ethernet 4 не привязан.
Загрузка 17:00:55, код 10. Команда (подтверждена владельцем; пакет уже установлен — `-SkipInstall`):
`run-m3b.ps1 -Version 0.7.0.50 -Stage m6-5b2 -SkipInstall -PublishedInf oem76.inf -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 250`.
Трассы `build/wdi-0.7.0.50-m6-5b2-skipinstall.*`, потерь событий 0. Две предыдущие попытки в этом цикле питания
остановились до gate (см. mhi-0.7.0.50-m6-5b.md).

## Итог
| Критерий | Результат |
|---|---|
| Gate | oem76 / 0.7.0.50, C0000021, EE 0, BhiTransfer 2, DmaRetained 0 |
| 4-way | M1 1, M2 1, M3 1, M4 1 (TX Ok), KeysOk; PTK idx 0, GTK idx 2 (RSC 0) |
| Смены GTK | **5 из 5**: 17:07:26, 08:26, 09:26, 10:26, 11:26 (ровно 60 с); KeyId 1→2→1→2→1 |
| Group 1/2 | ReplayCounter 3…7, KeyInfo 0x1382, MicOk 1, Decrypted 1 (пришли под PTK), GtkBytes 16, RSC 0 |
| INSTALL_KEY | Status 0 все 5, KeyFlags 0x1 (group), Ours 1, событие < 1 мс после отправки |
| Group 2 | 5 из 5 TX Ok с 1-й попытки, 7–29 мс, Protected (RekeyAnswered 5, Unanswered 0, Busy 0, Plain 0) |
| Первый multicast по новому ключу | M6RekeyPn Ok, PN 1, TID 16, кольцо 1: KeyId 1 через 312/348/401 мс, KeyId 2 через 2187 мс; после 4-й смены (KeyId 2) групповых кадров до 5-й не было; RekeyPnSeen 42 |
| PN | DropReplay **0**, кандидатов 0, LE; PTK 1→319 (PnOkUnicast 319), групповых Ok 313 |
| ping -S 192.0.2.13 -n 250 192.0.2.74 | **250/250**, 2–64 мс, среднее 15 мс (на точке телефона было 74) |
| Связь | 300 с (LinkUpMs 300006), deauth 0, SYS_ERR 0, Decrypt2–5 = 0, RekeyFailed пусто |
| R0 | Failed 0: BHIe 0x224, MHICTRL 0x200, MHISTATUS 0x201, 0x3008 = 0x4, 0x1F80500 = 0, 0x1F80504 = 0x14B6E65 |

После прогона: PMK в трассе нет; WpaKey удалён; маркер на месте; Problem NONE. DMA удержан — до следующего прогона обесточить ПК.

## Хвост ap.log после прогона
Снят владельцем 17:14 (`tools\ap-check.ps1 -Mode Tail -Label "после прогона"`), build/ap-0.7.0.50-2.log с строки 1367. Часы ноутбука
в UTC, ПК — UTC+3; сдвиг около 4 с (14:06:39 UTC точки = 17:06:35 ПК). Время ниже — UTC ноутбука.
- 14:06:39 AP-STA-CONNECTED XX:XX:XX:XX:XX:XX, «pairwise key handshake completed (RSN)», EAPOL-4WAY-HS-COMPLETED.
- Смены GTK 14:07:30, 08:30, 09:30, 10:30, 11:30: на каждую «sending 1/2 msg», «received EAPOL-Key frame (2/2 Group)»
  через 10–16 мс, «group key handshake completed (RSN)» — 5 из 5, invalid MIC нет.
- 14:12:30, шестая смена — уже после конца окна драйвера (300 с, 17:11:35): ответа нет, 4 попытки по 1 с,
  «group key handshake failed (RSN) after 4 tries», deauth reason 16 в 14:12:33, AP-STA-DISCONNECTED. Это следствие
  остановки этапа: драйвер при завершении не шлёт deauth/disassoc, точка держит станцию до первой неотвеченной смены.
