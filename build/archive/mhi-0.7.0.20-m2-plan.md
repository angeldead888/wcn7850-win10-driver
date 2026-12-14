# M2 — повторный холодный прогон 0.7.0.20

Первый прогон получил успешный ответ TARGET_CAP и остановился на разборе Board ID. Hex тела ответа не попал в ETW. Новый разбор учитывает отсутствие board_info, а трасса покажет, был ли TLV на карте. [Прогон 0.7.0.19](mhi-0.7.0.19-m2.md)

| Сообщение | Проверка |
|---|---|
| TARGET_CAP 0x0024 | Обязательный result 0x02 длиной 4 байта. board_info 0x11 читается как LE32, при отсутствии используется 0xFF. Некорректная длина или дубликат 0x11 отклоняются. Неизвестные TLV пропускаются по длине. |
| IND_REGISTER, HOST_CAP, RESPOND_MEM | Обязательный result 0x02. Дополнительные поля пропускаются по длине, поскольку не участвуют в этом сценарии. |
| BDF_DOWNLOAD 0x0025, M3_INFO 0x003c | Обязательный result 0x02. Каждый сегмент BDF требует успешного ответа. M3 требует собственного ответа. |
| FW_MEM_READY 0x0037, FW_READY 0x0038 | Отдельные индикации от найденного WLFW с пустым телом по схеме. Допускаются структурно корректные дополнительные TLV. Оборванные TLV отклоняются. |

[ath12k QMI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#1178) · [OpenBSD qwz](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c)

В OEM `New/Wlan` подсистема `105B:E0F7` для `17CB:1107` однозначно попадает в `QcWlan_NCM865_M.ndi` → `BD_NCM865.reg` → `bdwlan_wcn785x_2p0_ncm865.elf`. Это соответствие подтверждает INF. Обработка `0xFF` внутри OEM SYS не проверена. Наш драйвер допускает этот файл для точного PCI ID с REV_01 и использует принятый или дефолтный `board_id` как QMI `file_id`. При отсутствии точного соответствия прогон завершится перед regdb/BDF. Событие `WlfwBdfSelection` содержит PCI ID, ревизию, наличие board_info, QMI file_id, секцию INF и выбранный файл. [OEM INF](../../vendor/New/Wlan/qcwlan64.inf#L46)

ath12k при отсутствии board_info подставляет 255. Для WCN7850 ключ в `board-2.bin` имеет вид `bus=pci,vendor=17cb,device=1107,subsystem-vendor=105b,subsystem-device=e0f7,qmi-chip-id=<chip>,qmi-board-id=255`, с добавлением `variant` при наличии. При промахе ath12k ищет ключ без варианта, затем standalone `board.bin`. В запрос QMI передаёт board ID как file ID. В этом прогоне используется OEM-комплект и его проверенные хеши. [ath12k PCI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/pci.c.html#1632) · [Поиск платы](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#518) · [Поля запроса BDF](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#2935) · [Хеши OEM-комплекта](mhi-0.7.0.19-m2-plan.md)

WDK 19041, InfVerif, Inf2Cat для Windows 10 2004+ x64, проверка подписей SYS/CAT и четыре модельных теста прошли. Модель покрывает отсутствие board_info при наличии неизвестных TLV, повреждённый TLV, file ID 255 в запросе BDF и формат индикации FW_READY. [Пакет](diagnostic-package-0.7.0.20/wcn7850.inf) · [Сборка](wdk-0.7.0.20.txt) · [Тесты](m2-test-0.7.0.20/tests-output.txt) · [Подписи](package-0.7.0.20.txt)

## Один аппаратный прогон после подтверждения

1. Полностью выключить и обесточить ПК и карту после прогона 0.7.0.19. После включения сверить тестовый режим, привязку `oem43.inf`, наличие резервного `oem42.inf` и маркера `HKLM\SYSTEM\CurrentControlSet\Services\wcn7850\State\MhiColdTransferM2`. Запустить ETW до установки.
2. Привязать 0.7.0.20 при установленном маркере. Сверить новое опубликованное имя INF, блокировку Open маркером и отсутствие публикации DMA. Если путь отличается, остановиться. Удалить только маркер M2, затем один раз запустить устройство. Драйвер проверит исходный PBL и заново установит маркер до публикации DMA.
3. Сохранить `WlfwTarget`, `WlfwBdfSelection`, ACK каждого сегмента regdb/BDF, ACK M3 и отдельный FW_READY 0x0038 либо первый отказ. Для всех RX/TX на IPCR ETW пишет исходный размер и первые 1024 байта в hex. При остановке проверить счётчики потерь ETW и сохранить `M2OpenResult` и PnP.
4. При любом исходе сохранить маркер и удержать опубликованные DMA до полного снятия питания. При необходимости отката после обесточивания удалить только новый опубликованный INF, затем проверить привязку `oem43.inf`. Повтор требует отдельного согласования. [Откат](../ROLLBACK.md)
