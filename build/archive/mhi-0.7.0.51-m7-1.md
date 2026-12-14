# Прогон 0.7.0.51 (M7-1, REO_CMD/STATUS только наблюдение), 12.12.2026 18:00 — M7-1 пройден

Подтверждён владельцем. ПК обесточен 17:52–17:58 (System 1074 «Выключение питания», загрузка 17:58:33). Перед gate (чтение): маркер
на месте; ICS — Ethernet 3 (public) → Ethernet (private), Ethernet 4 не привязан; маршрут по умолчанию через Ethernet 3.
Точка: проверка `ap-check.sh Check` через ключ SSH (BatchMode, только чтение) — build/ap-check-0.7.0.51.txt: пароль MATCHES,
канал 44, 40 МГц, CCMP, ieee80211w=0, wpa_group_rekey=60. PMK: `wpa-key.ps1 -Check` — ключ владельца от 16:38 есть (без -Set).
Команда: `run-m3b.ps1 -Version 0.7.0.51 -Stage m7-1 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300`.
Пакет установлен как **oem77.inf**. Трассы `build/wdi-0.7.0.51-m7-1-manual.*`. События M7-1 взяты из XML.

## Итог
| Критерий | Результат |
|---|---|
| Gate | oem77 / 0.7.0.51, C0000021, InitialEe 0, BhiTransfer 2, DmaRetained 0 |
| ReoRingProbe ×4 | DpInit 18:00:47, PeerAssoc 18:00:54, AfterPing 18:06:24.094, Halt 18:06:24.096: Layout 1, Read 1, CmdTpSlot 0, StatusHpSlot 0, 0x3020 = 0, 0x30ac = 0, AllZero 1, Pending 0 |
| Статусы REO | 0 (ReoStatuses 0, ReoUnexpected 0, ReoHpBad 0, ReoNonZero 0); ReoStatusRaw не было |
| ping -S 192.0.2.13 -n 300 192.0.2.74 | **300/300**, 2–1004 мс, среднее 18 мс; один пик 1004 мс (#121), остальные < 100 мс |
| Смены GTK | **5**: RekeyInstalled 5, Answered 5, Unanswered 0, Failed пусто |
| PN | DropReplay **0**, кандидатов 0, PnOkUnicast 327, PnOkGroup 104 |
| Связь | KeysOk, LinkUpMs 330002 (окно 330 с), deauth 0, SYS_ERR 0, RxErrors 0; Decrypt0 438, Decrypt1 2, Decrypt2–5 0 |
| R0 | Failed 0, BHIe 0x224 |
| После | PMK в трассе нет; WpaKey удалён; маркер на месте; Problem 0 |

## ADDBA/DELBA от точки Ubuntu (пассивно, путь — WMI MGMT_RX; в кольцах данных 0, RxNotDataRaw 0)
- **16 ADDBA Request**, все TID 0, BufSize 64, Timeout 0, A-MSDU 1, immediate, ToUs 1, токены 1…16 подряд, SSN 1, 3, 4, 5, 22, 37 … 197.
  Первый — через 76 мс после link up (до 4-way), следующие 3 — с шагом ~1,5 с, затем каждые ~15 с.
- На каждый — **DELBA** от точки (initiator 1, TID 0, reason 37) через 1,01–1,07 с: мы не отвечаем, точка снимает запрос по тайм-ауту.
- После 16-й пары (18:04:00, 186 с после link up) запросов больше нет. AddbaResp 0, прочих BA-кадров 0. Ничего не отвечено.
- Вывод для REO-3: путь прихода установлен (MGMT_RX), точка Ubuntu ADDBA шлёт — для REO-3 телефон не обязателен.

## Хвост ap.log (build/ap-0.7.0.51.log, ключ SSH, время UTC точки)
- 1797087658.9 AP-STA-CONNECTED, pairwise handshake completed; группа: 5 × «group key handshake completed» (691, 751, 811, 871, 931).
- 994.6 — шестая смена уже после окна драйвера: «group key handshake failed (RSN) after 4 tries», AP-STA-DISCONNECTED, 999.7 deauth.
- **Новое:** с 995.9 по 1049.6 — 47 строк «Data/PS-poll frame from not associated STA XX:XX:XX:XX:XX:XX» и deauth в ответ:
  после конца этапа карта ещё передаёт кадры (vdev/peer не сняты). Связано с открытым вопросом 2 (нет deauth при завершении).

DMA удержан с 18:00 — перед следующим прогоном обесточить ПК.
