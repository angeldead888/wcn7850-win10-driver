# Прогон 0.7.0.31 (M4b + set_antenna + M4c)

Холодный старт (загрузка 20:30:17), один запуск `run-m3b.ps1 -Version 0.7.0.31`, пакет oem58.inf.
ETW: build/wdi-0.7.0.31-m3b-manual.{etl,xml}, сводка — wdi-0.7.0.31-m3b-manual-stages.txt. 584 события, потерь 0.

## Итог: успех
- M4cStop: M4bSent=11, M4cSent=11/11, WmiCredits=2 (из 2), HostEvents=0, SysErrEvents=0, WaitMs=2000.
- WmiCreditWait: 20 команд, TimedOut=0 у всех; максимум ожидания 32 мс (RTS_THRESHOLD), 4 мс (TX_ENCAP после VDEV_CREATE).
- CE3 posted=22, CE4 posted=9, AllComplete=1 на обоих.
- QMI/WLFW 28/28 ответов Result=0; M2OpenResult Status 0x0; DMA удержан, PowerOffRequired=1.

## Caps (ETW)
- M4Caps: Bands=0x3, Tx2g/Rx2g/Tx5g/Rx5g=0x3 — совпадает с регрессом на кадрах 0.7.0.30.
- M4MacPhyCap: 5 записей (phy0: 0x3; phy1..4: band 0x2, 5G-маски 0x3).
- M4aStop: hw_max 69 → TXPOWER 80, MAC XX:XX:XX:XX:XX:XX.

## Событие после M4c
- 20:32:06.089 (через ~1.1 с после RTS): WMI 0x1D00A, 16 байт, не декодировано, сырые байты
  `0AD00100 04004700 00000000 00001200`. Группа 0x1D — не разбирать без эталона; вопрос ревьюеру.

## Состояние
DMA удержан, маркер восстановлен скриптом; нужно полное обесточивание. Откат: `-Rollback -PublishedInf oem58.inf`.
