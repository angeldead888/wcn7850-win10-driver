# M3b — холодный прогон 0.7.0.26: пройден до HTT version

10 декабря 2026 г., Windows 10 19044.7811. ПК выключен в 15:25, загружен в 15:32:53. Прогон подтверждён владельцем: `run-m3b.ps1 -Version 0.7.0.26`. Пакет установлен как `oem49.inf`. Gate в 15:35:54: `Status=0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0`, DMA не опубликован. Затем маркер M2 снят, выполнен один холодный restart, через 60 с маркер восстановлен. Потери ETW — 0, 389 событий провайдера. Событий `M3bTimeout`, `M3bSendFailed`, `CeBadCompletion`, `WmiServiceAvailableRaw`, `M3bMemoryRequestsStop` нет. [Gate](wdi-0.7.0.26-m3b-manual-gate.xml) · [Хеши и подписи](package-0.7.0.26.txt)

| Точка | Результат |
|---|---|
| M2 | 0x35 → 0x37 → M3_INFO → 0x38 (15:35:55.142). CE выделено 1 850 111 байт. |
| HTC READY | 15:35:55.181893, pipe 2: `credits=2`, `credit_size=2176`, `endpoints=5`. |
| HTT / WMI connect | service 0x300 → ep 1 (`MaxMessage=2040`, без кредитов), 0x100 → ep 2 (2 кредита). Setup complete отправлен. |
| SERVICE_AVAILABLE | id 0x3, 64 байта, `Decode=0`. Кадр байт-в-байт совпадает с отвергнутым в 0.7.0.25. |
| SERVICE_READY | id 0x1, 348 байт, `Decode=0`. |
| SERVICE_READY_EXT / EXT2 | 0x4009 (1580 байт) и 0x4022 (1344 байта), `Decode=0`. |
| Сервисы | `WmiServices`: `PhyMask=0x1`, 1 PHY, `HostRadios=1`, `ServiceReadyExt2=1`, bitmap 48 байт в ETW. |
| mem_reqs | `MemoryRequests=0`: прошивка не запросила память хоста, ветка `M3bMemoryRequestsStop` не сработала. |
| DP | `DpPrepared`: 17 колец, CMEM 0x113000, 32 767 idle links, 280 SPT-страниц. Все кольца DP ниже 4 ГБ (0x980…–0x996…). |
| WMI INIT | 15:35:55.186591, 340 байт на pipe 3. Кредиты WMI 2 → 1. Тег INIT `0x4A` (74), RESOURCE_CONFIG `0x4B`. |
| Прочие события после INIT | 0x16005 `UPDATE_FW_MEM_DUMP`, 0xB00B (имени нет в qwz и ath12k), 2 × 0x3A003 `REG_CHAN_LIST_CC_EXT`, 0x1D021 (имени нет). Все пропущены как `WcnMissing`, без ошибки. |
| WMI READY и MAC | 15:35:55.279414, `Status=0`, MAC `XX:XX:XX:XX:XX:XX` (одноадресный, ненулевой). |
| DBS | `PDEV set DBS` отправлен, ответ 0x4010 `Decode=0`. Кредиты вернулись трейлером (1 → 2). |
| HTT version | Запрос на ep 1, ответ `Major=3, Minor=157`. |
| Итог | `M2OpenResult.Status=0x0`, `QmiResult=1`, `WlfwStage=13`. M3b завершён через 102 мс после HTC READY. |
| Первая ошибка | Нет. |

DMA удержан: `PowerOffRequired=1`, `DpRetained=1`, `WmiMemoryRetained=1`, маркер M2 восстановлен. PnP код 10 ожидаем: диагностический Open не поднимает адаптер. Привязан `oem49.inf` (0.7.0.26), `oem48.inf` (0.7.0.25) остаётся в хранилище. Перед любым следующим запуском нужно полное обесточивание. [Трасса ETW](wdi-0.7.0.26-m3b-manual.etl) · [XML](wdi-0.7.0.26-m3b-manual.xml) · [Сводка этапов](wdi-0.7.0.26-m3b-manual-stages.txt) · [Потери](wdi-0.7.0.26-m3b-manual-summary.txt) · [Консоль](wdi-0.7.0.26-m3b-manual-console.log)
