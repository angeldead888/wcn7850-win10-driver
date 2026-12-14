# M4a — сверка qwz и ath12k: стоп по п.1, код не писался

Сверку выполнил `tools/ref-layout.ps1`: выдержки заголовков компилируются MSVC, затем печатаются `sizeof`/`offsetof` и значения макросов. Полная таблица: [ref-layout-0.7.0.27.md](ref-layout-0.7.0.27.md). Источники и SHA-256: [SOURCE.txt](ath12k-reference/SOURCE.txt). Значения из `.c` файлов (размеры колец, фильтр) сверены по тексту: строки qwz.c и ath12k указаны ниже. Версия 0.7.0.27 не собиралась, `wcn7850.inf` не менялся.

## Совпало (основа для M4a)

| Что | Значение |
|---|---|
| `struct htt_srng_setup_cmd` | 52 байта, 13 слов в том же порядке; маски INFO0/INFO1/INTR_INFO/INFO2_INTR_LOW_THRESH/RESPONSE_REQUIRED совпадают |
| `struct htt_rx_ring_selection_cfg_cmd` | 68 байт, смещения всех полей и маски смещений TLV совпадают |
| HTT id | H2T VERSION_REQ, SRING_SETUP 0xB, RX_RING_SELECTION_CFG 0xC; T2H VERSION_CONF |
| HTT тип/номер кольца | SW_TO_HW 1, HW_TO_SW 0, SW_TO_SW 2; RXDMA_HOST_BUF 0, HOST1_TO_FW_RXBUF 5, RXDMA_NON_MONITOR_DEST 7; `DP_SW2HW_MACID(x)=x+1` |
| `hal_rx_desc_wcn7850` | 400 байт: msdu_end_tag 0, mpdu_start_tag 144, pkt_hdr_tlv 272. `hal_desc_sz` = 400 в обоих (qwz.c:1456, ath12k wifi7/hal.c:34). Комментарий qwz.c:14084 («512 vs 472») к WCN7850 не относится: 472 — это union `hal_rx_desc` |
| Фильтр WCN7850 | rx_filter MPDU_START\|RX_PACKET\|MSDU_END (0xD); flags2 BAR 0x1000000; flags3 MCAST\|UCAST\|NULL_DATA (0x1240000); буфер `DP_RXDMA_REFILL_RING_SIZE` 2048; packet offset 400, header 272, mpdu_start 144, msdu_end 0 (qwz.c:14061, ath12k wifi7/dp_rx.c:2176) |
| Записи колец | RXDMA_BUF — `hal_wbm_buffer_ring` 8 байт; RXDMA_DST — `hal_reo_entrance_ring` 32 байта |
| ID колец SW2RXDMA | BUF0 0xA0, BUF1 0xA1, DMAC_CMN_ID_START 0xA0, PMAC1_ID_START 0xB8 |
| Размеры | ERR_DST 1024, REFILL 2048, DP_RX_BUFFER_SIZE 2048, выравнивание 128 |

## Расхождения

| # | Что | qwz | ath12k | Влияние на байты H2T |
|---|---|---|---|---|
| 1 | Размер `rx_mac_buf_ring[0..1]` | 2048 (литерал qwz.c:8918) | `DP_RX_MAC_BUF_RING_SIZE` 4096 (dp.h:214, dp_rx.c:1711) | Да: `INFO1.RING_SIZE` в SRING_SETUP ×2 |
| 2 | Размер `rx_refill_buf_ring` | `DP_RXDMA_BUF_RING_SIZE` 4096 (qwzvar.h:991) | `dp_params->rxdma_buf_ring_size` (профиль, dp_rx.c:1702); значение в core.c не получено — GitHub вернул 429 | Не известно |
| 3 | Номер кольца `WMAC1_RXDMA2SW0` (rxdma_err_dst) | 0xB9 | 0xBA (в ath12k перед ним добавлен `SW2RXDMA1_STATBUF`), `RINGS_PER_PMAC` 7 и 8, `RING_ID_MAX` 0xCC и 0xCF | Косвенное: номер задаёт слот hp/tp в общих страницах rdp/wrp (qwz.c:20109, 20128). Адреса передаются прошивке явно, так что это внутренний индекс хоста |
| 4 | Маска `INFO2_PRE_FETCH_TIMER_CFG` | BIT(16) | GENMASK(18,16) | Нет: обе стороны пишут 0 (qwz.c:13868) |

Расхождения 3 и 4 на сами байты H2T не влияют. Расхождения 1 и 2 влияют на длину колец: какой эталон взять, решает ревьюер.

## Что выяснилось для кода (на будущее, не реализовано)

- **Общие страницы rdp/wrp.** Для LMAC-колец hp/tp живут в них: dst hp = `rdp + ring_id`, src tp = `rdp + ring_id`, src hp и dst tp = `wrp + (ring_id − 0xA0)` (qwz.c:20077–20130). В нашем коде у UMAC-колец M3b есть адрес указателя на каждое кольцо (`pointer` в `M3bDpRing`, wdi_miniport.c:715). Общих страниц rdp/wrp с индексом по ring_id нет: grep по `src` не находит `rdp`, `wrp`, `LMAC`, `RXDMA`. Для M4a нужно выделить слоты LMAC-колец (ниже 4 ГБ) и передать их адреса в SRING_SETUP.
- **Тип колец WCN7850.** RXDMA_BUF имеет тип PMAC, колец 2 (qwz.c:19520); refill — `SW2RXDMA_BUF0` → HTT `HOST1_TO_FW_RXBUF` (SW_TO_SW); mac_buf[i] → `RXDMA_HOST_BUF` (SW_TO_HW, `LOOP_CNT_DIS`) (qwz.c:13740–13754).
- **Ответ на SRING_SETUP.** По умолчанию его нет: бит `RESPONSE_REQUIRED` не ставится (qwz.c:13868).

## Нужно решение ревьюера

1. Размер mac_buf: 2048 (qwz) или 4096 (ath12k)?
2. Размер refill: 4096 (qwz) или дождаться значения профиля ath12k (повторить скачивание `core.c` позже)?
3. Номера колец: принять нумерацию qwz для внутренних слотов rdp/wrp?
