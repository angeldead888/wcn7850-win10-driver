# Прогон 0.7.0.54 (M7-4, REO-2: проверка PN в REO) — 13.12.2026, ПРОЙДЕН

Трассы: `build/wdi-0.7.0.54-m7-4-manual-*`, вывод — `build/run-0.7.0.54-out.txt`, план — `build/run-plan-0.7.0.54.md`
(с дополнениями 1–4). Точка: до gate `build/ap-check-0.7.0.54.txt`, после — `build/ap-0.7.0.54.log`.

## До gate
- Цикл питания: ПК загружен 13.12 10:33 после обесточивания (подтверждено владельцем, «ДА»).
- Пакет: 7 хешей = package-0.7.0.54.txt; подписи sys/cat Valid, CN=WCN7850 NCM865 Diagnostic Test (02AB0708…8A16).
- Маркер на месте; «Ethernet 4» к ICS не привязана (ICS: Ethernet 3 → Ethernet); маршрут по умолчанию — Ethernet 3.
- Точка восстановлена (AP-RESTORE, `~/save/restore.sh`, пароль ввёл владелец), запуск `~/start-ap.sh` 11:04.
  Check: MATCHES, канал 44 (5220), 40 МГц HT40+, CCMP, rekey 60. WpaKey DPAPI есть (12.12 16:38).
- 11:05: ping 192.168.137.2 — да; ssh BatchMode — ок, hostapd=1 (`build/net-0.7.0.54-pre.txt`).

## Результат
| Критерий | Ожидание | Факт |
|---|---|---|
| UPDATE_RX_QUEUE PN, TID 0..15 | 16 × Success, ≤ 1 с | 16/16 Success, 13 мс (13030 мкс), 1 опрос |
| Порядок | после PTK, до AUTHORIZE | 06.653 PTK KeyEvent 0 → 06.666 ReoCmdResult Pn → GTK → AUTHORIZE |
| GET_QUEUE_STATS TID 0 | PN ≠ 0, = host ±1 (48 бит) | Pn0=0x149, Pn1=0 → 329; HostPnLastPtk 329 (Δ 0) |
| GET_QUEUE_STATS TID 16 | PN 0 | 0 (NumMpdu 0) |
| PnCheckFailed / ErrGroup | 0 | 0 / 0; ReoErrRaw нет; ErrSeenReo 0, ErrSeenWbm 0, ErrBadHead 0 |
| DHCP, ping | ≥ 297/300 | 192.0.2.13/24; 300/300, 1–68 мс, среднее 14 |
| GTK | ≥ 4, PnOkGroup растёт | RekeyInstalled 5, PnOkGroup 229 |
| DropReplay / кандидаты | 0 / 0 | 0 / 0 |
| M7Disconnect | как M7-3 | Done 11 мс: StopData, Deauth (ACK, статус 0), PeerDelete, Unmap, DeleteResp, VdevDown/Stop, Stopped |
| SYS_ERR | 0 | 0 |

- Статистика TID 0: Ssn 322, NumMpdu/NumMsdu 322, FIO 322, Duplicate/Timeout/LateRx/2k-jump 0.
  Счёт хоста по новому признаку QoS (mpdu_start): OurTid0Mpdu 322 = NumMpdu, OurTid0Group 0, QosNull 0, NonQos 234.
- Кольцо REO: 18 команд/18 статусов, все пробы AsExpected=1, Pending 0; M7R0 Failed 0.
- ADDBA/DELBA и ping > 100 мс: 16 AddbaReq + 16 Delba (TID 0, по одной паре каждые ~15 с, Delba через ~1 с);
  пиков ping > 100 мс нет (макс. 68 мс). Сводка — конец `wdi-0.7.0.54-m7-4-manual-summary.txt`.
- Точка: 4-way 1 раз, deauth reason 3 от нашего M7Disconnect, других отключений нет.

## После
- Установлен oem80.inf (0.7.0.54). PMK в трассе нет, `WpaKey` удалён, маркер на месте.
- 11:12: ping 192.168.137.2 — да; ssh BatchMode — ок, hostapd=1 (`build/net-0.7.0.54-post.txt`).
- DMA удержан (M2DmaRetained PowerOffRequired=1) — перед следующим прогоном ПК обесточить.
- `$Protected` в run-m3b.ps1: добавить oem80 при следующей сборке.
