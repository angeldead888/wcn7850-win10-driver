# M4 — план от WMI READY до результатов скана (по qwz, код не писался)

Основа — OpenBSD qwz (`build/m2-reference/qwz.c`), сверка с ath12k `wmi.h`. Все теги, id команд и событий, параметры посчитаны скриптом [`tools/m4-symbols.ps1`](../tools/m4-symbols.ps1) → [m4-symbols.md](m4-symbols.md). Против ath12k расходится только `WMI_TAG_MAX` (конец enum, нами не используется). Исходная точка — состояние после M3b 0.7.0.26: WMI READY, DBS, HTT version 3.157 ([отчёт](mhi-0.7.0.26-m3b.md)).

## Последовательность qwz после HTT version

`qwz_core_start` (qwz.c:18712) заканчивается HTT version. Затем `qwz_core_qmi_firmware_ready` → `qwz_core_pdev_create` (qwz.c:19019, 18873) → `qwz_dp_pdev_alloc` (14167). Потом при `ifconfig up` `qwz_init` → `qwz_mac_start` (qwz.c:355, 22381) → `qwz_mac_op_start` + `qwz_mac_op_add_interface` и `ieee80211_begin_scan` (qwz.c:364) → `qwz_scan` (24095).

| # | Шаг qwz | Сообщение | Тег TLV | Id | qwz.c |
|---|---|---|---|---|---|
| 1 | Нет обработчика: `rxdma1_enable=false` (qwz.c:1898+), rx_pdev_alloc возвращает 0 | — | — | — | 14035 |
| 2 | HTT SRING_SETUP: rx_refill_buf_ring (RXDMA_BUF, mac 0) | HTT H2T | — | `SRING_SETUP` 0xB | 14121, 13786 |
| 3 | HTT SRING_SETUP: rx_mac_buf_ring[0..1] (RXDMA_BUF, 2048 записей) | HTT H2T ×2 | — | 0xB | 14129, 8917 |
| 4 | HTT SRING_SETUP: rxdma_err_dst_ring[0] (RXDMA_DST) | HTT H2T | — | 0xB | 14142 |
| 5 | HTT RX_RING_SELECTION_CFG на rx_mac_buf[0..1]: MPDU_START\|RX_PACKET\|MSDU_END, смещения TLV, `rx_packet_offset = hal_desc_sz = 512` | HTT H2T ×2 | — | `RX_RING_SELECTION_CFG` 0xC | 14061–14111 |
| 6 | pdev_set_param PMF_QOS=1, DYNAMIC_BW=1, ARP_AC_OVERRIDE=0 | WMI | `PDEV_SET_PARAM_CMD` 0x52 | 0x4003; параметры 0x22, 0xA, 0x23 | 21630–21646, 16839 |
| 7 | DFS phyerr offload enable | WMI | 0x250 | 0xA005 | 21654, 16951 |
| 8 | HTT PPDU_STATS_CFG (default) | HTT H2T | — | 0x11 | 21661, 13894 |
| 9 | pdev_set_param MESH_MCAST_ENABLE=1 | WMI | 0x52 | 0x4003 / 0x8F | 21669 |
| 10 | SCAN_CHAN_LIST: каналы из REG_CHAN_LIST_CC_EXT, при ошибке разбора — «world» 1–11 и 36–165 (passive для 5 ГГц), maxpower 40 | WMI | `SCAN_CHAN_LIST_CMD` 0x4F + ARRAY_STRUCT 0x12 + `CHANNEL` 0x50 | 0x3003 | 21690, 21402, 16990, 11065 |
| 11 | Монитор-статус: в qwz отключён (`#if 0`), ничего не шлётся | — | — | — | 21549–21576 |
| 12 | LRO config (hash seed) | WMI | `LRO_INFO_CMD` 0x1AA | 0x1D010 | 21714, 16876 |
| 13 | IDLE_PS_CONFIG=1, если `hw_params.idle_ps` | WMI | 0x52 | 0x4003 / 0x2C | 21717 |
| 14 | VDEV_CREATE STA (`type 2`, subtype 0, MAC из WMI READY, chains 2G/5G) | WMI | `VDEV_CREATE_CMD` 0x56 + 0x12 + `VDEV_TXRX_STREAMS` 0x19B | 0x5001 | 22222, 18313 |
| 15 | vdev_set_param TX_ENCAP=native wifi (0x30), RX_DECAP (0x5B), NSS (0x22) | WMI | `VDEV_SET_PARAM_CMD` 0x5F | 0x5008 | 21794–21820, 22240 |
| 16 | STA PS: RX_WAKE_POLICY=WAKE, TX_WAKE_THRESHOLD=ALWAYS, PSPOLL_COUNT=NO_MAX; PS mode DISABLED | WMI | 0x6D; 0x6C | 0x9002; 0x9001 | 22273–22310 |
| 17 | TXPOWER_LIMIT2G/5G (2 единицы на dBm), RTS_THRESHOLD | WMI | 0x52; 0x5F | 0x4003 (0x3, 0x4); 0x5008 (0x1) | 22329–22342, 21579 |
| 18 | START_SCAN: scan_id `ATH12K_SCAN_ID` 0xA000, req_id 1, PASSIVE (0x1) без SSID, dwell 50/150, max 20000 мс, события STARTED\|COMPLETED\|BSS_CHANNEL\|FOREIGN_CHAN\|DEQUEUED, bssid ff:ff:… | WMI | `START_SCAN_CMD` 0x4D + 0x10 (каналы) + 0x13 (SSID, BSSID) + 0x11 (IE) | 0x3001 | 24154, 23849, 17234 |
| 19 | SCAN_EVENT: STARTED 0x1 → FOREIGN_CHAN 0x8 / BSS_CHANNEL 0x4 → COMPLETED 0x2; START_FAILED 0x40 | WMI RX | `SCAN_EVENT` 0x24 | 0x3001 | 11574, 11422 |
| 20 | MGMT_RX: beacon и probe response приходят WMI-событием, кадр в ARRAY_BYTE | WMI RX | `MGMT_RX_HDR` 0x2C + 0x11 | 0x7001 | 11852, 11762, 11782 |

Важно: в STA-скане qwz кадры beacon/probe response приходят **по WMI MGMT_RX (0x7001)**, а не через HTT/REO RX (qwz.c:11852 → `ieee80211_input`). Поэтому для результата скана буферы RXDMA и разбор `hal_rx_desc` не нужны. Обязательны только шаги 2–5: qwz выполняет их до `mac_start`, и прошивка WCN7850 ждёт настроенные LMAC-кольца с правильными смещениями TLV (qwz.c:14074–14090). Окно до 11D (`WMI_11D_SCAN_START`) в qwz отключено из-за падения прошивки (22430).

## Кольца DP/HTT

- **Уже есть (M3b, ETW `DpRingInitialized`, 17 колец):** WBM idle link, TCL/WBM, REO dst/exception/release, REO routing, CMEM/SPT. Не меняются.
- **Нужны для M4 (нет в коде):** `rx_refill_buf_ring` (RXDMA_BUF), `rx_mac_buf_ring[0..1]` (RXDMA_BUF, 2048 записей), `rxdma_err_dst_ring[0]` (RXDMA_DST). Все DMA-адреса ниже 4 ГБ, удерживаются до обесточивания. Размеры `DP_RXDMA_BUF_RING_SIZE`, `DP_RXDMA_ERR_DST_RING_SIZE`, `DP_RXDMA_REFILL_RING_SIZE` определены в `qwzvar.h`, локальной копии нет — скачать перед кодом.
- **Не нужны:** monitor dst/status (`rxdma1_enable=false`, монитор-статус `#if 0`), TX-кольца данных, peer/REO queue (до ассоциации), TX mgmt (скан пассивный).
- **Буферы RXDMA:** qwz наполняет refill (`qwz_dp_rxbufs_replenish`, 13536, через `qwz_dp_rxdma_buf_setup`, 8949). Для M4a буферы не выставляем, кольца пустые — одна переменная.

## Разбиение: одна переменная на прогон

| Шаг | Что добавляется | Остановка и критерий | Риск |
|---|---|---|---|
| **M4a** | Шаги 2–5: 4 кольца RXDMA и HTT SRING_SETUP ×4 + RX_RING_SELECTION_CFG ×2. Буферы не выставляются. | Стоп через 2 с после последнего HTT TX. Успех: TX-completion CE4 на все 6 сообщений, нет MHI SYS_ERR/RDDM, нет неожиданных HTT T2H. Сырой T2H в ETW. | Неверные смещения → крах прошивки позже, при трафике |
| **M4b** | Шаги 6–13: pdev params, DFS offload, PPDU stats, SCAN_CHAN_LIST, LRO, idle PS. Каналы — фиксированный «world»-список qwz (11065). Тело REG_CC_EXT (тег 0x3AA) только в сыром ETW; разбор регуляторики — отдельным шагом. | Стоп после LRO/IDLE_PS + 2 с. Успех: возвращаются кредиты WMI (их 2), нет SYS_ERR, неизвестные события в `WmiUnknownRaw`. | Кредиты: 2 на ~10 команд, нужен поток трейлеров |
| **M4c** | Шаги 14–17: VDEV_CREATE STA + vdev/PS/txpower параметры. | Стоп + 2 с. Успех: кредиты вернулись, нет SYS_ERR. Ответного события на VDEV_CREATE в qwz нет (сверить с ath12k при необходимости). | — |
| **M4d** | Шаги 18–20: один пассивный START_SCAN, сначала 1 канал (2412 МГц), затем полный список. | Ожидание SCAN_EVENT COMPLETED ≤ 25 с. Успех: STARTED → … → COMPLETED, ≥1 MGMT_RX (beacon) с BSSID/SSID/частотой/SNR в ETW. Сырые первые 64 байта каждого MGMT_RX. | START_FAILED/DEQUEUED; 0 beacon при отсутствии AP рядом |

Перед каждым прогоном — полное обесточивание. Все шаги идут в одном холодном цикле после M3b, остальной путь не меняется.

## Открытые вопросы (перед кодом)

1. Скачать `qwzvar.h` (размеры колец, `hal_rx_desc_wcn7850`, смещения TLV для RX_RING_SELECTION_CFG) — не GPL, но копировать только числа.
2. Формат HTT SRING_SETUP (qwzreg.h:12707+) и RX_RING_SELECTION_CFG — посчитать поля скриптом так же, как WMI.
3. Нужен ли ответ на SRING_SETUP: в `qwz_dp_htt_htc_t2h_msg_handler` (13145) ответа нет; ждём только completion.
4. Регуляторика: два события 0x3A003 в M3b — разбор `WMI_TAG_REG_CHAN_LIST_CC_EXT_EVENT` 0x3AA (qwz.c:10926) отдельным шагом после M4d.
