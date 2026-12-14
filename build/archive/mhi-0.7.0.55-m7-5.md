# Прогон 0.7.0.55 (M7-5, REO-3: приём ADDBA, только RX) — 13.12.2026, ПРОЙДЕН

Трассы: `build/wdi-0.7.0.55-m7-5-manual-*`, вывод — `build/run-0.7.0.55-out.txt`, план — `build/run-plan-0.7.0.55.md`.
Точка: до gate `build/ap-check-0.7.0.55.txt`, после — `build/ap-0.7.0.55.log`. Сеть: `build/net-0.7.0.55-pre.txt`, `-post.txt`.

## До gate
- ПК загружен 13.12 11:37 после прогона 0.7.0.54 (11:11); владелец подтвердил план, п.1 — обесточивание.
- Пакет: 7 хешей = package-0.7.0.55.txt; подписи sys/cat Valid (02AB0708…8A16). Маркер на месте.
- ICS: Ethernet 3 → Ethernet; «Ethernet 4» не привязана; маршрут по умолчанию — Ethernet 3.
- Точка: hostapd с 11:04, Check MATCHES, канал 44 (5220), 40 МГц, CCMP, rekey 60. WpaKey DPAPI есть. Ping и ssh — ок.

## Сессия BA (TID 0)
| Шаг | Время | Факт |
|---|---|---|
| ADDBA Request точки | 11:40:05.646 (87 мс после up, после AUTHORIZE) | token 1, TID 0, bufsz 64, timeout 0, immediate, A-MSDU 1, SSN 1 |
| UPDATE_RX_QUEUE {64, SSN 1} | 11:40:05.657 | Success, 11.6 мс, 1 опрос |
| PEER_REORDER_QUEUE_SETUP | сразу | отправлен (ba_valid 1, окно 64) |
| ADDBA Response (MGMT_TX, desc 3) | 11:40:05.661 | MGMT_TX_COMPLETION статус 0 (ACK), AckRssi −46; всего 15.6 мс от очереди |

- Ответ (сырые байты): `D0000000 XXXXXXXXXXXX XXXXXXXXXXXX XXXXXXXXXXXX 0000 03 01 01 0000 0310 0000` —
  status 0, token 1, params 0x1003 (A-MSDU, immediate, TID 0, bufsz 64), timeout 0.
- **Точка больше не шлёт ADDBA и DELBA:** за 330 с один AddbaReq, DELBA 0 (в 0.7.0.54 — 16 + 16 по тайм-ауту).
  M7BaStop: Accepted 1, RespAcked 1, Repeats 0, DelbaRx 0, ActiveMask 0x1, сессия активна 330 с до отключения.
- ap.log: hostapd не пишет агрегацию (её ведёт mac80211 ядра) — строк BA нет; подтверждение — отсутствие повторов и DELBA.

## Остальные критерии
| Критерий | Факт |
|---|---|
| REO-статусы | все Success: PN 16/16 (13 мс), Addba 1/1, Stats 2/2; 19 статусов, Pending 0 |
| ping | 300/300, 2–41 мс, среднее 15; пиков > 100 мс нет |
| PnCheckFailed / DropReplay / кандидаты | 0 / 0 / 0; кольца ошибок пусты |
| GET_QUEUE_STATS TID 0 | Ssn 318, CurIdx 61, NumMpdu 318, 2k-jump 0, LateRx 0, Duplicate 0, Timeout 0, Info4 0; PN 324 = хост 324 |
| TID 16 | PN 0, пусто |
| GTK | RekeyInstalled 5, PnOkGroup 141 |
| M7Disconnect | Done 11 мс: deauth ACK (статус 0), Unmap, DeleteResp, VdevStopped; DELBA и REO не слались (решение 4) |
| SYS_ERR | 0 |

- QdescInfo0 в памяти хоста 0x08000803 до и после — REO держит дескриптор у себя, копия хоста не меняется (как ожидалось).
- Наблюдение: GroupUp 0 (в 0.7.0.54 — 5) при PnOkGroup 141: групповые кадры прошли проверку PN, но в Windows не
  отданы ни разу. На критерии не влияет; причина не выяснялась — вопрос ревьюеру.

## После
- Установлен oem81.inf. PMK в трассе нет, `WpaKey` удалён, маркер на месте.
- 11:46: ping 192.168.137.2 — да; ssh — ок, hostapd=1.
- DMA удержан — перед следующим прогоном обесточить ПК. `$Protected`: добавить oem81 при следующей сборке.

## GroupUp: разбор по трассам 0.7.0.54 и 0.7.0.55 (13.12, без прогона)
- Баланс кадров (M5cCount в конце): 54 — 565 = 2 EAPOL открытых + 5 EAPOL шифр. + 324 unicast в Windows + 5 group в Windows + 229 эхо;
  55 — 472 = 2 + 5 + 319 + 0 + 146 эхо. Filtered, Paused, NoBuffer, EthNotData/HeaderBad/Protected/NoSnap/TooLong/Open/Unknown — 0 в обеих.
- Group по PN: 54 — 234 = PnOkGroup 229 + PnLearn 5; 55 — 146 = 141 + 5 (PnLearn 7, unicast 324 = PnOkUnicast 322 + 2). Сходится,
  если PnLearn делится так (в трассе только сумма). Судьба PnOkGroup: эхо (SA = наш MAC) — всё, кроме 5 отданных в 54; отброшенных нет.
- GroupUp 0 в 55 — не потеря: чужих group-кадров точка в этом прогоне не прислала (в Windows: Multicast 0, Broadcast 0; в 54 — 2 и 3).
- 5 кадров 54: ethertype и SA из трассы не установить: M5cRx — первые 50 кадров, заголовок — первые 5; отданные среди 50 — №13, 31, 35 (ARP), unicast или group — неизвестно.
- Не хватает: событие на отданный group-кадр (DA, SA, ethertype, первые N); PnLearn и эхо раздельно по unicast/group. Код не менялся.
