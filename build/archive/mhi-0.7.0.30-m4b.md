# Прогон 0.7.0.30 (M4a с буферами refill + M4b) — 10 декабря 2026, 18:14

Холодный старт: выключение 18:06:53, загрузка 18:12:48. Один запуск `run-m3b.ps1 -Version 0.7.0.30`.
Gate: Status=0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0. Установлен **oem53.inf**,
один restart. ETW потерь 0. Файлы: `build/wdi-0.7.0.30-m3b-manual.{etl,xml}`, `-stages.txt`,
`-console.log`, `build/run-0.7.0.30-console.txt`.

**Итог: M4b пройден. `M2OpenResult Status=0x0`, SYS_ERR нет.**

## M4a
- 8 блоков по 1 МБ ниже 4 ГБ (0x81921000…0x97B84000), пересечений нет, 4095 буферов.
  `M4aRefill`: первый 0x97B84000, последний 0x81A20000, HeadWords=8190, слот 0x97CA0000
  (= база refill 0x97C98000 + 4096·8). Записи: 0: `0040B897 00060020` (адрес 0x97B84000,
  info1 0x20000600), последняя: `0000A281 00E6FF20` (info1 0x20FFE600) — как в модельном тесте.
- SRING_SETUP ×4 и RX_RING_SELECTION_CFG ×2 — байты по схеме 0.7.0.27 (адреса новые).
- Как и раньше, T2H 0x30 до первого H2T. CE4: posted 7, tail 0x1C, AllComplete=1.

## M4b (стартовал 34.608, через 2 с после M4a)
| # | Команда | Кредит до | Ждали, мс | Кредит вернулся |
|---|---|---|---|---|
| 0 | PMF_QOS=1 | 2→1 | 0 | — |
| 1 | DYNAMIC_BW=1 | 1→0 | 0 | +1 через 0,36 мс |
| 2 | ARP_AC_OVERRIDE=0 | 1→0 | 0 | +1 через 0,2 мс |
| 3 | DFS_PHYERR_OFFLOAD_ENABLE | 1→0 | 0 | +1 |
| 4–5 | HTT PPDU_STATS_CFG mac0/mac1 | ep1 | — | — |
| 6 | MESH_MCAST_ENABLE=1 | 1→0 | 0 | +2 |
| 7 | SCAN_CHAN_LIST world (696 Б) | 2→1 | 2 | — |
| 8 | LRO_CONFIG | 1→0 | 0 | +1 сразу, +1 через 1,15 с |

Байты всех TX совпадают с эталонами `tests/m4b.c` (LRO — свои случайные сиды).
`M4bStop`: Sent=9, WmiCredits=2 = WmiCreditsInitial. CE3 posted 9 / tail 0x24, CE4 posted 9 / tail 0x24,
AllComplete=1 у обоих. Тайм-аута не было, снимок `M4bTimeout*` не писался.

## RX
- Одно WMI-событие 0x1D00A (16 байт, 1,15 с после LRO, вместе с последним кредитом):
  `0AD00100 04004700 00000000 00001200` → `WmiUnknownRaw`. По `tools/m4-symbols.ps1`
  (build/m4-symbols.md:211, qwzreg.h = ath12k) это **WMI_WLAN_FREQ_AVOID_EVENTID**. (Исправлено:
  первоначально имя было ошибочно выведено ручным подсчётом enum как VDEV_GET_KEEPALIVE.)
  Не разбиралось (по заданию — только сырые байты). Имена событий — только из m4-symbols.
- HTT T2H после M4a не приходили.

## Вывод
Разница с 0.7.0.28/29 — только буферы refill до SRING_SETUP. С ними прошивка возвращает
кредиты WMI сразу (≤0,4 мс). Без буферов после M4a она не отвечала вообще.

Состояние: привязан oem53, маркер восстановлен, DMA удержан (M4aRingsRetained=1, включая
буферы refill; PowerOffRequired=1). Нужно полное обесточивание. Защищены oem47, oem49, oem50.
