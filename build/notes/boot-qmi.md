# Загрузка, QMI/WLFW, порядок до WMI READY (M2, M3)

## Порядок запуска

После WLFW 0x0038 продолжить ту же AMSS-сессию. `ath12k_core_qmi_firmware_ready` и `qwz_core_qmi_firmware_ready` ведут через WLAN_INI 0x002F → WLAN_CFG 0x0023 → WLAN_MODE 0x0022 (mission). Shadow v3 вычисляется до CFG. Память HAL/CE готовится заранее, программирование CE следует после mission. WLAN_CFG содержит target CE pipe config, service-to-pipe map и shadow reg v3. Таблицы брать из профиля WCN7850, проверять направление, размер элемента и количество.

HIF выставляет CE RX → HTC READY → HTT connect → WMI connect → HTC setup complete → WMI SERVICE_READY и нужные EXT/EXT2 → обязательные REO/DP ресурсы → WMI INIT → WMI READY с MAC. qwz явно вызывает cookie conversion и настройку RX-дескрипторов перед INIT, Linux распределяет эту работу по DP/HAL. M3a заканчивается на HTC READY, M3b — на WMI READY. [ath12k core](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#868) · [ath12k QMI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/qmi.c.html#3439)

## Подтверждённые особенности M2

HOST_CAP feature_list 0x18 (TLV 0x27, LE64) входит в рабочую базу. board_info необязателен, дефолтный board_id=255. OEM regdb отправляется как bdf_type=4, ELF платы как 1, file_id=255. CAL_DONE 0x003E в успешном прогоне не наблюдался, FW ready пришёл как 0x0038. Все четыре OEM-файла и SHA-256 закреплены в [проверке пакета](../archive/package-0.7.0.22.txt). Значение 0xCAFECACE в BHI после AMSS само по себе не означает ошибку загрузки.

## Контрольные точки

ETW должен показать ACK INI/CFG/MODE, CE init, HTC READY, HTT/WMI endpoints, service bitmap и число радио, WMI INIT и WMI READY с MAC. Сохранять ограниченный hex первых HTC/WMI кадров. Проверять размеры TLV, индексы, credits, адреса и таймауты по эталону. Для M5–M6 сверить RX_BE_PADDING0_BYTES и раскладку hal_rx_desc_wcn7850 с актуальным ath12k.
- По снимку qwz: WLAN_INI 0x002F — TLV 0x10 со значением 1. WLAN_MODE 0x0022 — TLV 0x01 LE32 со значением 0, TLV 0x10 со значением 0. WLAN_CFG 0x0023 — версия WIN в 0x10, целевые 9 CE в 0x11 (по 5 LE32), 14 записей service-to-pipe в 0x12 (по 3 LE32), shadow v3 в 0x17 (по LE32). Счётчики элементов массивов однобайтовые. Конечный нулевой элемент карты qwz в QMI не включается.
- После HTC setup complete ath12k ждёт SERVICE_READY и SERVICE_READY_EXT, а при установленном бите 220 ждёт также SERVICE_READY_EXT2. SERVICE_AVAILABLE дополняет 128 базовых битов расширенными сегментами. EXT содержит карту PHY в hardware-mode capabilities. Для WCN7850 один хостовый pdev может объединять несколько PHY. После WMI READY эталон переводит single-pdev в DBS и проверяет HTT VERSION. Ожидается major 3. [ath12k core](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/core.c.html#868) · [ath12k WMI](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath12k/wmi.c.html#4928)
- num_mem_reqs находится по смещению 72 в фиксированном SERVICE_READY TLV. В использованных ветках ath12k/qwz есть выходной INIT host-memory ABI, но нет выделения по входному mem_reqs. Для входного TLV использована родственная WMI TLV раскладка req_id, unit_size, num_unit_info, num_units. Для динамических единиц берётся согласованный INIT лимит vdev/peer плюс один. Размер единицы выравнивается на 4 байта. INIT отправляет 32-битные адреса chunks, все DMA-диапазоны целиком ниже 4 ГиБ. Эта ветка проверена на синтетических ненулевых запросах, фактическое число запросов OEM покажет холодный прогон. [ath10k WMI TLV](https://codebrowser.dev/linux/linux/drivers/net/wireless/ath/ath10k/wmi-tlv.c.html) · [ath10k подсчёт единиц](https://raw.githubusercontent.com/torvalds/linux/master/drivers/net/wireless/ath/ath10k/wmi.c)

## Индикации WLFW (сверка 13.12, к аудиту констант; код не менялся)
- Эталоны: qwzreg.h:6798–6801 и ath12k qmi.h (master, 13.12) — REQUEST_MEM 0x35, FW_MEM_READY 0x37, FW_READY 0x38; FW_INIT_DONE_IND и 0x21 нет ни там, ни там.
- Трасса 0.7.0.61 (17:06:18): приходят только 0x35 (Stage 4), 0x37 (Stage 5), 0x38 (Stage 9; принята веткой нашего `WlfwFwInitDone`).
- Итог: наш `WlfwFwInitDone` = 0x38 — это FW_READY_IND (расходится только имя); `WlfwFwReady` = 0x21 (имя и id не из эталонов) не приходит, ветка мёртвая.
### M7-11 · WLFW и отказ DMA, 14.12.2026
- qwz.c:6109–6112,6156–6157,6256–6368 — request_mem_enable и fw_mem_ready_enable включены, mem_cfg_mode=0. При отказе на 0x35 хост посылает 0x36 с mem_seg_len=0 и ждёт FAILURE.
- qwz.c:6366–6376,19098–19101 — expect_fwmem_req=1, EBUSY и ещё одно ожидание 0x35. Размеры задаёт FW. Затем 0x36 с адресами → SUCCESS → FW_MEM_READY 0x37. В .66 выход до 0x36, нулевой count запрещён (wlfw_m2.c:186).
- [ath12k qmi.c](https://github.com/torvalds/linux/blob/master/drivers/net/wireless/ath/ath12k/qmi.c#L2409) — без FIXED_MEM_REGION при отказе выше [512 КиБ для WCN7850 hw2.0](https://github.com/torvalds/linux/blob/master/drivers/net/wireless/ath/ath12k/wifi7/hw.c#L439) ставит target_mem_delayed, освобождает память, EAGAIN → пустой 0x36. Ожидается FAILURE с error=0 и новый 0x35 мелкими сегментами.
- qwz.c:6297–6313 требует выравнивать базу до степени двойки ≥ размера (здесь 8 МиБ), предупреждает о сбое FW. [ath12k](https://github.com/torvalds/linux/blob/master/drivers/net/wireless/ath/ath12k/qmi.c#L2600) использует 64 КиБ, сначала запрашивает точный размер. Достаточность 64 КиБ и повтор на нашей FW не проверены.
