# M2 — разбор ожидания готовности после M3

Трасса 0.7.0.20 содержит успешный ACK `M3_INFO` и затем около 10 с без RX. Ни 0x0021, ни 0x0038 не пришли. Исправление подписки обосновано, причина молчания OEM WLFW пока не установлена. [ETW](wdi-0.7.0.20-m2-cold.etl) · [Декодированная трасса](wdi-0.7.0.20-m2-cold.xml)

## IND_REGISTER

Транзакция 2 отправила тело `100100011504004C454E4B160100011701000118010001`. Ответ вернул `result=0, error=0`. Дополнительный TLV 0x10 длиной 8 содержит нули.

| TLV | Поле | 0.7.0.20 | ath12k WCN7850 и qwz |
|---|---|---|---|
| 0x10 | fw_ready_enable | 0x01 | 0x01 |
| 0x15 | client_id | 0x4B4E454C | 0x4B4E454C |
| 0x16 | request_mem_enable | 0x01 | 0x01 |
| 0x17 | fw_mem_ready_enable | 0x01 | 0x01 |
| 0x18 | fw_init_done_enable | 0x01 | 0x01 |
| 0x1B | cal_done_enable | Отсутствует | 0x01 |
| 0x11 | pin_connect_result_enable | Отсутствует | Отсутствует |

[ath12k, схема подписки и функция отправки](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#817) · [OpenBSD qwz](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c)

В Qualcomm CNSS `FW_READY_IND` имеет номер 0x0021, `FW_INIT_DONE_IND` — 0x0038. В ath12k и qwz обработчик готовности регистрируется на 0x0038 под именем `FW_READY_IND`. В 0.7.0.21 включены все пять подписок, логируются обе индикации и их стадия. 0x0038 принимается начиная с TARGET_CAP, 0x0021 — со стадии M3. Завершение требует успешного ACK M3 и одной из этих индикаций. Остальные индикации регистрируются в ETW с признаком `Expected=false`. [ath12k qmi.h](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.h.html#34) · [Qualcomm CNSS WLFW](https://android.googlesource.com/kernel/msm/+/7313d41a7d228987888a2600e85159118da39b09/drivers/net/wireless/cnss2/wlan_firmware_service_v01.h)

## Порядок и M3

Проверяемый путь ath12k WCN7850 после готовности памяти — TARGET_CAP → regdb → ELF BDF → M3_INFO → ожидание готовности. В этой ветке нет DEVICE_INFO, а `download_calib=false` в профиле WCN7850 hw2.0. qwz проходит TARGET_CAP, regdb, ELF BDF и M3_INFO, затем ждёт 0x0038. Наш порядок совпадает. Запрошенный прошивкой сегмент CAL типа 4 уже выделен в RESPOND_MEM. [ath12k qmi.c](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#3600) · [Профиль WCN7850](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/hw.c.html#1404) · [OpenBSD qwz](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c)

Драйвер 0.7.0.20 проверил SHA-256 `phy_ucode20.elf` и скопировал все 299 660 байт в DMA. В ETW запрос содержит адрес `0x98190000` (64 КиБ выравнивания) и размер `0x4928C` (299 660 байт). В ath12k копируется весь M3 из комплекта прошивки или весь отдельный `m3.bin`. В qwz отдельный файл копируется целиком в DMA с выравниванием 64 КиБ. OEM INF включает `phy_ucode20.elf` в набор, в OEM SYS есть строки `phy_ucode20.elf` и `m3_info_req_msg_v01`. Связь между ними в исполняемом пути OEM SYS не подтверждена. OEM-файл и linux-firmware `m3.bin` имеют одинаковую длину и формат ELF32 LE, но разное содержимое и SHA-256. ACK подтверждает приём параметров, а исполнение M3 по этой трассе проверить нельзя. [OEM INF](../../vendor/New/Wlan/qcwlan64.inf#L911) · [Загрузка M3 в ath12k](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#3124)

0.7.0.21 логирует DMA-адрес и фактическую длину M3. После ACK ждёт готовность 20 с. По таймауту сохраняет EE, MHISTATUS и SYSERR и дочитывает оба кольца через локальные курсоры. Снимок не обновляет общий указатель записи, не звонит в doorbell и не переоткрывает IPCR. Для валидных поздних RX completion сохраняется hex пакета.

## Согласованный прогон с OEM

Первым выполняется один холодный прогон 0.7.0.21 с OEM-комплектом. Все четыре SHA-256 совпадают с 0.7.0.20. InfVerif, Inf2Cat и проверка подписей SYS/CAT пройдены. После подтверждённого полного снятия питания запустить ETW, привязать новый пакет с сохранённым маркером и подтвердить остановку до публикации DMA. Затем снять только маркер M2 и один раз запустить устройство. В отчёте сопоставить время CAL_DONE (0x003E) с запросом и ACK M3, записать номер индикации готовности, а при таймауте сохранить EE, MHISTATUS, SYSERR и содержимое обоих колец. После прогона сохранить маркер и удержать DMA до снятия питания. Для отката после обесточивания удалить только новый INF и проверить возврат к `oem44.inf`. [Проверка пакета и хешей](package-0.7.0.21.txt) · [Номер CAL_DONE в Qualcomm CNSS](https://android.googlesource.com/kernel/msm/%2B/7313d41a7d228987888a2600e85159118da39b09/drivers/net/wireless/cnss2/wlan_firmware_service_v01.h)

## Контрольный план linux-firmware

Этот вариант рассматривается только при отсутствии индикации готовности в согласованном OEM-прогоне.

Ревизия `e0a3f55f139c624fb074fb97ce6c3fb49acc3ef4`, каталог `ath12k/WCN7850/hw2.0`.

| Путь | Размер | SHA-256 |
|---|---:|---|
| `ncm865/amss.bin` | 6 111 296 | `FFBCCCBDFB19402B734132544D30C4C6DD940E71FE6C530AC11E9C6F494B3477` |
| `ncm865/m3.bin` | 299 660 | `0E72F44DF7DEFC269FE92DCEA25D4D409046C04B77D41C510C52879B3DFC1055` |
| `board-2.bin` | 2 253 964 | `1ABEE7132DBCCB523CCA44A8DE4E8968AA7BF5A5FCC032C338F687F94EA5BF4E` |

Точный ключ BDF — `bus=pci,vendor=17cb,device=1107,subsystem-vendor=105b,subsystem-device=e0f7,qmi-chip-id=2,qmi-board-id=255`. В контейнере одна запись с этим именем, 88 872 байта, SHA-256 `CFBBAB46C6880200AF84B564F8B72BF6035827E4581D73C01AA0BA15B0AB43CF`. Chip ID 2 подтверждён TLV 0x10 текущего TARGET_CAP. Вариант `QC_5` тоже существует, для него нужно отдельное подтверждение идентификатора платы. Для regdb в том же контейнере есть запись `bus=pci` на 24 310 байт, SHA-256 `ADA3F31B2E57AF3E7A9AFD3EAB7B26A8067A0132CBAD3212E02BB3F1F218C459`. [Закреплённая ревизия linux-firmware](https://kernel.googlesource.com/pub/scm/linux/kernel/git/firmware/linux-firmware/+/e0a3f55f139c624fb074fb97ce6c3fb49acc3ef4/ath12k/WCN7850/hw2.0/) · [Выбор regdb в ath12k](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#576)

1. После согласования подготовить отдельный подписанный пакет на базе исправлений 0.7.0.21. Для загрузки использовать длину и SHA-256 `amss.bin` и проверить разбиение BHI/BHIe по WCN7850. Проверять хеш контейнера, извлекать одну точную запись BDF и брать regdb из того же контейнера. Если TARGET_CAP изменит ключ, завершить до передачи regdb/BDF. Копировать `m3.bin` целиком. Прогнать WDK, InfVerif, Inf2Cat и модель с этими файлами перед аппаратной установкой.
2. Полностью снять питание с ПК и карты. После включения сохранить `oem44.inf` и `oem43.inf`, включить ETW, привязать новый пакет при сохранённом маркере M2 и подтвердить блокировку публикации DMA. Из PowerShell администратора запустить `clear-m2-marker.ps1 -ColdPowerRemoved`, затем один раз запустить устройство.
3. Сохранить ETW от PBL до первого отказа или готовности, включая порядок индикаций, BDF-ключ и ACK M3. После окончания сохранить маркер и удержать опубликованные DMA до обесточивания. Для отката после снятия питания удалить только новый INF и проверить возврат к `oem44.inf`. Повторов без отдельного согласования не выполнять. [Откат](../ROLLBACK.md)
