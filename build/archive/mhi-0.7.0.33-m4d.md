# Прогон 0.7.0.33 (M4d2: пассивный скан всех 24 каналов world)

Холодный старт (загрузка 21:29:03), один запуск `run-m3b.ps1 -Version 0.7.0.33`, пакет oem60.inf.
ETW: build/wdi-0.7.0.33-m3b-manual.{etl,xml}, сводка — wdi-0.7.0.33-m3b-manual-stages.txt.

## Итог: частичный успех — COMPLETED есть, LINK 5 пойман, LINK 2 не пойман
- M4cStop как раньше: M4b 11, M4c 11/11, кредиты 2/2, SYS_ERR 0.
- START_SCAN (индекс 22, 284 байта) ушёл сразу, кредит был (WaitedMs=0).
- SCAN_EVENT, scan_id 0xA000:
  - STARTED +17 мс;
  - 24 FOREIGN_CHAN: 2.4 ГГц и 5 ГГц парами одновременно (две радиочасти, DBS), шаг ~155 мс;
  - COMPLETED +2518 мс, reason 0.
- M4dStop: MgmtRx=23, Beacons=23, TargetLink2=0, TargetLink5=2, Malformed=0, TimedOut=0, кредиты 2/2, HostEvents=0, SysErr=0.
- M2OpenResult Status 0x0, DMA удержан.

## LINK 2 (2437): разбор окна без кадров
- FOREIGN_CHAN 2437 пришёл на +808 мс (в паре с 5280), следующий 2442 — на +962 мс.
- С +808 до +1327 мс не было ни одного MGMT_RX ни на одной радиочасти: 2437, 2442, 2447 и 5280, 5300, 5320.
- Все 0x7001 (23) приняты и разобраны, 0 malformed; CE-ошибок и потерь ETW нет.
- Поток событий в окне обычный: DIAG 0x1D011 ~14 / 250 мс, CHAN_INFO 0x4002, SCAN_EVENT. Затора WMI не видно.
- В M4d1 (один канал 2437) beacon LINK 2 пришёл на +86 мс, SNR 47.
- Причина по этим данным не определяется; гипотез не проверял. Вопрос ревьюеру; кандидаты — 0x4002 CHAN_INFO в этом окне (сейчас не разбирается) и время пребывания 2.4-ГГц радиочасти на канале.

## Все BSSID (beacon, rate 1000, status 0; N — число кадров; SNR/RSSI — максимум)
| # | BSSID | SSID | МГц | Канал | N | SNR | RSSI | |
|---|---|---|---|---|---|---|---|---|
| 1 | XX:XX:XX:XX:XX:XX | LINK 2-ext | 2412 | 1 | 1 | 34 | -62 | |
| 2 | XX:XX:XX:XX:XX:XX | TP-Link_5DF6 | 2417 | 2 | 1 | 13 | -83 | |
| 3 | XX:XX:XX:XX:XX:XX | MTS_HOME_E506 | 2422 | 3 | 1 | 29 | -67 | |
| 4 | XX:XX:XX:XX:XX:XX | MTS_GPON_f9c118 | 2427 | 4 | 2 | 39 | -57 | |
| 5 | XX:XX:XX:XX:XX:XX | MTS_GPON_fcf388 | 2427 | 4 | 1 | 21 | -75 | |
| 6 | XX:XX:XX:XX:XX:XX | 2_4G_MegaFon_FR1000-8304 | 2432 | 5 | 1 | 28 | -68 | |
| 7 | XX:XX:XX:XX:XX:XX | RT-WiFi-204 | 2452 | 9 | 1 | 40 | -56 | |
| 8 | XX:XX:XX:XX:XX:XX | MGTS_GPON_C1A7 | 2452 | 9 | 1 | 27 | -69 | |
| 9 | XX:XX:XX:XX:XX:XX | MGTS_GPON_49BE | 2462 | 11 | 1 | 24 | -72 | |
| 10 | XX:XX:XX:XX:XX:XX | MTS_GPON_f53c20 | 2462 | 11 | 2 | 24 | -72 | |
| 11 | XX:XX:XX:XX:XX:XX | MGTS_GPON_7519 | 2462 | 11 | 1 | 19 | -77 | |
| 12 | XX:XX:XX:XX:XX:XX | RT-WiFi-204 | 2462 | 11 | 1 | 38 | -58 | |
| 13 | XX:XX:XX:XX:XX:XX | MTS_GPON5_f9c118 | 5180 | 36 | 1 | 17 | -79 | |
| 14 | XX:XX:XX:XX:XX:XX | LINK 5 | 5220 | 44 | 2 | 53 | -43 | **цель LINK 5** |
| 15 | XX:XX:XX:XX:XX:XX | RT-5WiFi-204 | 5220 | 44 | 2 | 27 | -69 | |
| 16 | XX:XX:XX:XX:XX:XX | 171_5GHz | 5260 | 52 | 2 | 23 | -73 | |
| 17 | XX:XX:XX:XX:XX:XX | RT-5WiFi-16EE | 5260 | 52 | 2 | 15 | -81 | |

Каналы без кадров: 2437, 2442, 2447, 2457 и 5200, 5240, 5280–5320, 5745–5825. LINK 2-ext (XX:XX:XX:XX:XX:XX, 2412) — другой BSSID, целью не считается.

## Состояние
DMA удержан, маркер восстановлен скриптом; нужно полное обесточивание. Откат: `-Rollback -PublishedInf oem60.inf`.