# Прогон 0.7.0.32 (M4d1: пассивный скан 2437 МГц)

Холодный старт (загрузка 21:03:04), один запуск `run-m3b.ps1 -Version 0.7.0.32`, пакет oem59.inf.
ETW: build/wdi-0.7.0.32-m3b-manual.{etl,xml}, сводка — wdi-0.7.0.32-m3b-manual-stages.txt. 667 событий.

## Итог: успех
- M4cStop как в 0.7.0.31: M4b 11, M4c 11/11, кредиты 2/2, SYS_ERR 0.
- START_SCAN (индекс 22) отправлен сразу, кредит был (WaitedMs=0, TimedOut=0).
- SCAN_EVENT, scan_id 0xA000, req 1, vdev 0:
  - +2 мс STARTED (0x1), reason 7, freq 5180;
  - +2 мс FOREIGN_CHAN (0x8), freq 2437;
  - +157 мс COMPLETED (0x2), reason 0 (COMPLETED), freq 2437.
- M4dStop: ScanEvents=0xB, Started=1, Completed=1, MgmtRx=4, Beacons=4, TargetBeacons=1, Malformed=0,
  TimedOut=0, WmiCredits=2/2, HostEvents=0, SysErrEvents=0. M2OpenResult Status 0x0, DMA удержан.

## MGMT_RX (все beacon, 2437 МГц / канал 6, rate 1000, phy_mode 2, status 0)
| # | BSSID | SSID | SNR | RSSI | buf_len | мс |
|---|---|---|---|---|---|---|
| 1 | XX:XX:XX:XX:XX:XX | (пустой, скрытая сеть) | 29 | -67 | 82 | 70 |
| 2 | **XX:XX:XX:XX:XX:XX** | **LINK 2** | 47 | -49 | 376 | 86 |
| 3 | XX:XX:XX:XX:XX:XX | OLAX_LTE_1798 | 34 | -62 | 253 | 101 |
| 4 | XX:XX:XX:XX:XX:XX | RT-WiFi-4326 | 28 | -68 | 367 | 101 |
Первые 64 байта каждого кадра в ETW (M4dMgmtRx.Frame64); заголовок 802.11 и SSID IE совпадают с разбором.

## Неразобранные события (сырые, без декодирования)
- 0x1D011 — 7 штук по 1464–1492 байта, между STARTED и FOREIGN_CHAN.
- 0x4002 — 2 штуки по 112 байт, перед COMPLETED.
- 0x1D00A (WLAN_FREQ_AVOID) — 1 после M4c, как в 0.7.0.31.
Назначение 0x1D011/0x4002 по эталонам не сверялось — вопрос ревьюеру.

## Наблюдения
- STARTED пришёл с reason 7 и freq 5180 (домашний канал до перехода); COMPLETED — reason 0.

## Состояние
DMA удержан, маркер восстановлен скриптом; нужно полное обесточивание. Откат: `-Rollback -PublishedInf oem59.inf`.
