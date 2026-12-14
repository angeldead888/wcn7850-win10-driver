# Прогон 0.7.0.56 (M7-6, D5b R1: QMI WLAN_MODE OFF + STOP MHI 20/21) — 13.12.2026, ПРОЙДЕН

Трассы: `build/wdi-0.7.0.56-m7-6-manual-*`, вывод — `build/run-0.7.0.56-out.txt`, план — `build/run-plan-0.7.0.56.md`.
Точка: до gate `build/ap-check-0.7.0.56.txt`, после — `build/ap-0.7.0.56.log`. Сеть: `build/net-0.7.0.56-pre.txt`, `-post.txt`.

## До gate
- ПК загружен 13.12 12:22 после прогона 0.7.0.55 (DMA с 11:40); владелец подтвердил план.
- Пакет: 7 хешей = package-0.7.0.56.txt; подписи Valid (02AB0708…8A16). Маркер на месте.
- ICS: Ethernet 3 → Ethernet; «Ethernet 4» не привязана; маршрут по умолчанию — Ethernet 3.
- Точка: Check MATCHES, канал 44 (5220), 40 МГц, CCMP, rekey 60. WpaKey есть. Ping и ssh — ок. Запуск с `-WaitSeconds 380`.

## R1 (12:29:41, после M7Disconnect Done)
| Шаг | Факт |
|---|---|
| Регистры Before | MHICTRL 0x200, MHISTATUS 0x201 (M0, SYSERR 0), EE 2 |
| WLAN_MODE OFF | txn 29, mode 4, TX слот 35 (было 34 занято), **ответ Result 0 Error 0 за 34 мс** |
| AfterQmi | те же 0x200 / 0x201 / 2 |
| Quiescing, force wake | 0x3004 = 1, read back 0x1 |
| STOP 20 | completion 0x21, указатель 0x99672020 (слот 2), **код 1, 16 мс** |
| STOP 21 | completion 0x21, 0x99672030 (слот 3), **код 1, 16 мс** |
| Контексты каналов | слово 0 было 0x2 (карта поставила RUNNING), после STOP — 0x4 (STOP) у обоих |
| Event rings | ring 0: прочих 0; ring 1: 1 событие — канал 21, тип 0x22, код 2 (EOT), 52 байта, после ответа (не разобрано: drain не декодирует) |
| AfterStop | 0x200 / 0x201 / 2. Всего R1 85 мс, записей 4 (+ TX doorbell QMI) |
| Через 5 с | 0x200 / 0x201 (SYSERR 0), EE 2 |

- Чип после R1 остаётся в M0, AMSS — как и ожидалось без M3/RESET.
- **Тишина 10 с (101 выборка):** ни одна сумма не менялась — MHI arena, IPCR RX, CE arena, DP rings, RX buffers;
  новых control-событий 0, SYSERR 0, SysErrFree5s = 1. Контрольного окна до STOP нет: неподвижность памяти может
  означать и остановку DMA, и просто отсутствие трафика после отключения станции.

## Остальные критерии
| Критерий | Факт |
|---|---|
| ping | 300/300, 2–31 мс, среднее 15; пиков > 100 мс нет |
| BA | ADDBA TID 0 через 90 мс после up: Accept, REO Success, Response ACK; повторов и DELBA нет |
| PnCheckFailed / DropReplay / кандидаты | 0 / 0 / 0; ErrGroup 0 |
| GET_QUEUE_STATS TID 0 | PN 329 = хост 329, NumMpdu 324, 2k-jump 0, Duplicate 0, **LateRx 1** (в 0.7.0.55 — 0) |
| GTK | RekeyInstalled 5 |
| M7Disconnect | Done 12 мс: deauth ACK (0), Unmap, DeleteResp, VdevStopped |
| SYS_ERR | 0 (WMI и MHI) |
| После R1 | M7R0: BHIe 0x224, ошибок чтения 0 (r1_halted не выставлен) |

## После
- Установлен oem82.inf. PMK в трассе нет, `WpaKey` удалён, маркер на месте.
- 12:30: ping 192.168.137.2 — да; ssh — ок, hostapd=1.
- DMA удержан — перед следующим прогоном обесточить ПК. `$Protected`: добавить oem82 при следующей сборке.
- Наблюдения для ревьюера: одно RX-событие канала 21 после ответа QMI (52 байта, не разобрано); LateRx 1 на TID 0.
