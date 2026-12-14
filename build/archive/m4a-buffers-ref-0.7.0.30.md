# Буферы RXDMA относительно HTT SRING_SETUP — qwz и ath12k (WCN7850)

## Порядок
| Шаг | qwz (build/m2-reference/qwz.c) | ath12k (build/ath12k-reference, master 2026-12-10) |
|---|---|---|
| 1. DP alloc: кольца + **буферы refill** | `qwz_core_qmi_firmware_ready` → `qwz_dp_alloc` :18978 → `qwz_dp_rx_alloc` :9086 → `qwz_dp_rxdma_buf_setup` :8949 → `qwz_dp_rxdma_ring_buf_setup(rx_refill_buf_ring)` :8879 → `qwz_dp_rxbufs_replenish(..., 0)` :13685 | `ath12k_core_qmi_firmware_ready` → `ath12k_dp_cmn_device_init` core.c:1365 → `ath12k_dp_setup` dp.c:1619 → `ath12k_dp_rx_alloc` dp.c:1577 → `ath12k_dp_rxdma_buf_setup` dp_rx.c:1760 → refill dp_rx.c:255, replenish dp_rx.c:244 |
| 2. HTC, WMI ready, HTT version | `qwz_core_start` :19006 (htc_wait_target :18737 … ver_req :18826) | `ath12k_core_start` core.c:1374 (946 … 1007) |
| 3. HTT SRING_SETUP | `qwz_core_pdev_create` :19019 → `qwz_dp_pdev_alloc` :18877 → `qwz_dp_rx_htt_setup` :14181: refill :14122, mac_buf[0..1] :14132, err_dst :14144, sel_config :14152 | `ath12k_core_pdev_create` core.c:895 → `ath12k_dp_pdev_alloc` → `ath12k_dp_rx_htt_setup` dp.c:873: refill dp_rx.c:1624, mac_buf :1634, err_dst :1646, mon_status :1668, sel_config :1679 |

**Вывод: в обоих эталонах refill наполнен буферами задолго до SRING_SETUP** (ещё до HTC). У нас в
M4a (0.7.0.27–0.7.0.29) все 4 кольца были пустыми.

## Какие кольца получают буферы
- **rx_refill_buf (SW2RXDMA_BUF0, 0xA0)** — единственное. mac_buf[0..1] (0xA1, 0xA8) хост
  не наполняет ни в qwz, ни в ath12k (это кольца прошивки). rxdma_err_dst — DST, буферов нет.
- ath12k для WCN7850 (rxdma1_enable=false) ещё наполняет и настраивает 2 кольца
  HAL_RXDMA_MONITOR_STATUS (dp_rx.c:272–281, 1665–1676). В qwz их нет (qwz_dp_rx_alloc
  :8894–8957, mon_status в mac_op_start под `#if 0`). По правилу «qwz основной» — не делаем.

## Сколько и какого размера
- Кольцо refill: 4096 записей по 8 байт (DP_RXDMA_BUF_RING_SIZE, qwzvar.h:991; entry =
  hal_wbm_buffer_ring, :19334). ath12k берёт размер из профиля.
- Число: `req_entries = 0` → заполняются все свободные (qwz :13563–13566, ath12k dp_rx.c:97–100).
  `src_num_free` при hp = tp = 0 = 4096 − 1 = **4095** (qwz :20987–20990). Предел — 12288
  rx-дескрипторов (ATH12K_RX_DESC_COUNT, qwzvar.h:1024), не ограничивает.
  В qwz `bufs_max` у refill не задаётся (0), в ath12k = 4096 (dp_rx.c:241); итог тот же — 4095.
- Размер буфера: **DP_RX_BUFFER_SIZE = 2048** (qwzvar.h:1007, ath12k dp.h:226), выравнивание 128.
  Всего 4095 × 2048 = 8 386 560 байт.
- Запись (qwz_hal_rx_buf_addr_info_set :13407; маски qwzreg.h:7697–7701 = ath12k hal.h:758–762):
  info0 = адрес[31:0]; info1 = адрес[39:32] (биты 7:0) | RBM (11:8) | cookie (31:12).
  RBM = HAL_RX_BUF_RBM_SW1_BM = 6 (qwz :1821, enum qwzvar.h:102–115).
  cookie = (ppt << 9) | spt, ppt = 256 + n/512 (RX SPT после 256 TX-страниц: qwzvar.h:1038–1044,
  ATH12K_HW_MAX_QUEUES = 4), spt = n % 512 (qwz_dp_cc_desc_init :8641–8642).
- Указатель: refill — LMAC-кольцо (id 0xA0 ≥ 160, qwz :20092–20095), hp пишется в память
  (qwz_hal_srng_access_end :7422–7432), в словах: 4095 × 2 = 8190. tp пишет карта.
- SPT: qwz кладёт в SPT адрес host-дескриптора (:8654–8655), это нужно только хосту при
  разборе REO/WBM. В 0.7.0.30 SPT остаётся нулевым (без обработки RX), как в M3b.

## План 0.7.0.30 (п.2–3 задания)
M4aPrepare: пул 4095 буферов по 2048 байт ниже 4 ГБ (8 блоков по 1 МБ, 512 буферов = 1 SPT-страница),
проверка пересечений, удержание до обесточивания; запись 4095 элементов refill, hp-слот = 8190 до
SRING_SETUP. M4b без изменений. При тайм-ауте кредита: hp/tp-слоты 4 колец M4a (было/стало).
