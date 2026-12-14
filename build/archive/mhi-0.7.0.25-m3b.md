# M3b — холодный прогон 0.7.0.25: остановка на первом WMI-событии

10 декабря 2026 г., Windows 10 19044.7811, ПК загружен в 14:42:45 после выключения в 14:38. Привязан `oem48.inf` (0.7.0.25). Прогон `run-m3b.ps1 -SkipInstall -PublishedInf oem48.inf` по подтверждению владельца. Gate через `restart-device` в 14:48:26: `Status=0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0`, DMA не опубликован. Затем маркер M2 снят, выполнен один холодный restart, через 60 с маркер восстановлен. Потери ETW — 0, 323 события провайдера за 14:48:32.354–14:48:32.923. [Gate](wdi-0.7.0.25-m3b-skipinstall-gate.xml) · [Хеши и подписи](package-0.7.0.25.txt)

| Точка | Результат |
|---|---|
| M2 | Путь до WLFW ready повторён: M3_INFO (msg 60, txn 25) `result=0`, индикация 0x38 (txn 3) через 4,6 мс. Далее msg 47, 35, 34 с `result=0`. CE выделено 1 850 111 байт. |
| CE | Инициализированы pipe 0–4: 16/512/64/32/2048 слотов, векторы 83–86, pipe 4 без вектора. |
| HTC READY | pipe 2, `credits=2`, `credit_size=2176`, `endpoints=5`. Кадр `00 00 0C 00 00 00 00 00 01 00 02 00 80 08 05 00 01 00 00 00`. |
| HTT connect | service 0x300 → endpoint 1, `MaxMessage=2040`, кредитов 0 (без flow control). |
| WMI connect | service 0x100 → endpoint 2, `MaxMessage=2040`, кредитов 2. Отправлен HTC setup complete. |
| Кредиты | Баланс endpoint 0 не менялся (0), трейлеров кредитов в принятых кадрах нет. |
| SERVICE_READY / EXT / EXT2 | Не получены. Первым на endpoint 2 пришло событие id `0x3` (SERVICE_AVAILABLE), 64 байта. |
| mem_reqs | Не достигнуты, `M3bMemoryRequestsStop` в трассе нет. |
| DP, WMI INIT, WMI READY, MAC, HTT version | Не достигнуты. |
| Первая ошибка | `WcnWmiEvent` → `Decode=1` (WcnInvalid) на id 0x3, этап 6. `M2OpenResult.Status=0xC000009C` (STATUS_DEVICE_DATA_ERROR), `WlfwStage=13`, `QmiResult=3`, `DmaRetained=1`. |

## Сырые байты первого WMI-события (RX, pipe 2, 72 байта)

```
HTC:  02 00 40 00 00 03 00 00              ep=2 flags=0 len=64 ctrl1=3
WMI:  03 00 00 00                          cmd_id=3
      14 00 2F 02 80 00 00 00 88 F4 75 DF 02 69 DD 02 5E F1 78 7C 15 F6 FD 6E
      20 00 10 00 2E EA F8 E3 03 04 55 8F 56 E3 EE 52 34 50 C8 18 00 02 00 00
      00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```

**Исправлено после разбора.** В первой редакции байты были расставлены неверно, отсюда ложная версия о сдвиге на 1 байт. Кадр корректен: TLV `tag=0x22F (559) len=20`, затем ARRAY_UINT32 `len=32`. Отказ вызван нашими константами: тег SERVICE_AVAILABLE 563 вместо 559 по qwz, ARRAY_UINT32 ожидается 16 байт. Подробности — [разбор](m3b-0.7.0.25-analysis.md).

DMA-буферы удержаны (`PowerOffRequired=1`), маркер M2 восстановлен, PnP код 10. Перед любым следующим запуском нужно полное обесточивание. [Трасса ETW](wdi-0.7.0.25-m3b-skipinstall.etl) · [XML](wdi-0.7.0.25-m3b-skipinstall.xml) · [Сводка этапов](wdi-0.7.0.25-m3b-skipinstall-stages.txt) · [Потери](wdi-0.7.0.25-m3b-skipinstall-summary.txt) · [Консоль](wdi-0.7.0.25-m3b-skipinstall-console.log)
