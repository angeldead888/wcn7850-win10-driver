# M2 — аудит 0.7.0.21 и план OEM-повтора 0.7.0.22

## MHI и QRTR

| Кольцо | 0.7.0.21 | OpenBSD qwz |
|---|---:|---:|
| Event ring 0 (control) | 32 TRE, 512 Б | 256 TRE |
| Event ring 1 (data) | 256 TRE, 4096 Б | 256 TRE |
| IPCR 20 и 21 | По 64 TRE, 1024 Б на канал, 63 доступные позиции | По 64 TRE |

К ACK M3 опубликован 31 TX TRE (25 запросов QMI, 5 RESUME_TX и 1 HELLO). Зарегистрировано 29 RX completions. При IEOT на каждом TRE ожидаются 31 TX и 29 RX, всего 60 data events. Трасса 0.7.0.21 не логирует по одному событию на TX completion, поэтому 31 — расчёт по TX TRE, а 55 вызовов DPC на векторе 2 — число MSI, не счётчик completions. ACK последнего TX доказывает, что устройство получило M3_INFO. При таймауте оба кольца пусты. На RX оставалось 34 из 63 исходно выставленных буферов.

При каждом успешном получении события `WcnTakeEvent` двигает локальный read cursor и записывает общий `WP` для возврата кредита. `WcnPollHostEvent` ставит барьер и пишет новый WP в event doorbell. Устройство владеет общим `RP`, хост читает его как producer. Это соответствует `mhi_ring_er_db`. Глубина control ring отличается от qwz, но в этой трассе до запуска IPCR было три управляющих события, а обе команды START завершились, так что размер менять для этого эксперимента нет оснований. [Linux MHI](https://codebrowser.dev/linux/linux/drivers/bus/mhi/host/main.c.html#116) · [OpenBSD MHI/PCI](https://raw.githubusercontent.com/openbsd/src/master/sys/dev/pci/if_qwz_pci.c)

Пять входящих QRTR v1 DATA имели `confirm_rx=1`, RX-слоты 6, 12, 17, 22 и 27. После каждого в ETW есть TX типа 7 `RESUME_TX`, TX-слоты 5, 11, 17, 23 и 29. Для всех пяти сверены node/port назначения и node/port в теле подтверждения. ACK M3 пришёл с `confirm_rx=0`.

## WLFW

Полученное из ETW тело HOST_CAP 0.7.0.21 — `10040001000000130100061401000116010001170100011A0100001C010000`.

| TLV | Поле | 0.7.0.21 | ath12k WCN7850 / qwz |
|---|---|---|---|
| 0x10 | num_clients, LE32 | 1 | 1 |
| 0x13 | nm_modem, u8 | 0x06 | 0x0E, дополнительно бит 0x08 для PCIe global reset |
| 0x14 | bdf_support, u8 | 1 | 1 |
| 0x16 | m3_support, u8 | 1 | 1 |
| 0x17 | m3_cache_support, u8 | 1 | 1 |
| 0x1A | cal_done, u8 | 0 | Поле состояния калибровки, 0 для исходной сессии |
| 0x1C | mem_cfg_mode, u8 | 0 | 0 (default) |
| 0x27 | feature_list, LE64 | Отсутствует | 0x18, биты QDSS_CFG_MISS (3) и PCIE_PERST_NO_PULL (4) |

Исправление 0.7.0.22 добавляет ровно один TLV `27 08 00 18 00 00 00 00 00 00 00`. Бит PCIe global reset остаётся выключенным до подтверждения пути D5b. Бит PERST_NO_PULL в feature_list запрашивает настройку подтяжки вывода PERST. Причинная связь отсутствующего feature_list с таймаутом ещё не установлена. [ath12k HOST_CAP](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#2159) · [Профиль WCN7850](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/hw.c.html#1462) · [Назначение PERST_NO_PULL](https://lists.infradead.org/pipermail/ath12k/2023-April/000327.html)

Тело RESPOND_MEM в ETW содержит `01 23 00 02` и две записи по 17 байт (адрес LE64, размер LE32, тип LE32, restore u8). Адреса и размеры совпадают с успешными выделениями: DDR `0x98800000`, 7 012 352, тип 1, restore 0, и CAL `0x82000000`, 8 454 144, тип 4, restore 0. Такой же формат и нулевой restore использует исходный путь ath12k. ACK и FW_MEM_READY получены. [Схема RESPOND_MEM](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#973) · [Отправка RESPOND_MEM](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#2370)

## Regdb, BDF и другие порты

В OpenBSD исправление от 9 декабря 2024 г. заменило ошибочный выбор board data на отдельный поиск регуляторных данных. Linux `ath12k_qmi_load_bdf_qmi` для regdb выбирает `ath12k_core_fetch_regdb` и `bdf_type=4`, для BDF — отдельный поиск платы и `bdf_type=1` (ELF). При отправке по QMI номер платы идёт как `file_id`. В Linux `board-2.bin` содержит раздельные типы записей. Для regdb сначала ищется точный ключ в записях REGDB, затем `bus=pci` и отдельный `regdb.bin`. В сохранённой ревизии для NCM865 найден `bus=pci`. [Коммит OpenBSD](https://github.com/openbsd/src/commit/ca79b5ce33772a7234d1bbe0b8e86532f2399ea6) · [ath12k QMI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#2920) · [Поиск regdb](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#576)

В Windows типы и выбор источника соответствуют этому пути. Четыре сегмента берутся из OEM `regdb.bin` (24 278 Б), 15 — из ELF платы (88 728 Б), для обоих `file_id=255`. Сверены первые 955 доступных байт данных каждого сегмента в ETW с соответствующим смещением исходного файла. Поля типа в конце длинных кадров за пределами ограничения ETW, значения проверены по кодировщику. Regdb по первым записям совпадает по структуре и кодам стран с извлечённой из Linux записью REGDB, а BDF начинается с ELF-заголовка. Хеши регуляторных данных двух комплектов различаются. Ошибочной подстановки BDF вместо regdb в наблюдаемом прогоне нет.

В FreeBSD DEVELOPER-NOTES описан успешный запуск на другой версии прошивки через штатный ath12k QMI. Заметки qwz-macos в `docs/DEPENDENCIES.md` описывают закрепление прошивки и хешей. В этих документах не найден разбор таймаута непосредственно после ACK M3. [FreeBSD DEVELOPER-NOTES](https://github.com/dcasati/freebsd-ath12k-wcn7850/blob/main/DEVELOPER-NOTES.md) · [qwz-macos docs](https://github.com/f0xeri/qwz-macos/blob/main/docs/DEPENDENCIES.md)

## Один OEM-повтор после согласования

1. Полностью обесточить ПК и карту после 0.7.0.21. Включить ETW, привязать подписанный OEM-пакет 0.7.0.22 при сохранённом маркере M2 и подтвердить остановку до публикации DMA. Снять только маркер M2 под администратором и один раз запустить устройство.
2. По hex подтвердить новый HOST_CAP и его ACK. Сохранить результат памяти, CAL_DONE, ACK M3 и готовность 0x0021/0x0038 или первый отказ. По таймауту записать EE, MHISTATUS, SYSERR и оба кольца.
3. Удержать DMA и маркер до обесточивания. Для отката после снятия питания удалить только новый INF и проверить возврат к `oem45.inf`. Не начинать контрольный linux-firmware без итогов этого OEM-повтора. [План linux-firmware](mhi-0.7.0.21-m2-analysis.md#контрольный-план-linux-firmware)

WDK, InfVerif, Inf2Cat, подписи SYS/CAT и четыре модельных теста прошли. Модель сравнивает всё тело нового HOST_CAP. Все SHA-256 OEM совпадают с 0.7.0.21. [Пакет](package-0.7.0.22.txt) · [Модель](m2-test-0.7.0.22/tests-output.txt)
