# M5 — план: ассоциация с открытой сетью и данные (по qwz, код не писался)

Основа — OpenBSD qwz (`build/m2-reference/qwz.c`, `qwzreg.h`), сверка с ath12k. Исходная точка — состояние после M4d 0.7.0.33: vdev 0 STA создан, скан даёт beacon LINK 2 @2437 и LINK 5 @5220 ([отчёт](mhi-0.7.0.33-m4d.md)). Цель M5 — открытая сеть без шифрования (`peer->sec_type = OPEN`, qwz.c:22664). Для теста нужна открытая точка или гостевая сеть: **уточнить у владельца**, LINK 2/5 могут быть с WPA.

Числовые значения (id команд и событий, теги, параметры) в M5a посчитает скрипт по образцу `tools/m4-symbols.ps1` → `build/m5-symbols.md`. Раскладки структур проверит `tools/ref-layout.ps1 -Set m5*` против ath12k. Ниже — только имена и строки qwz.

## Последовательность qwz (net80211 SCAN → AUTH → ASSOC → RUN)

`qwz_newstate_task` (qwz.c:1027) по переходам вызывает `qwz_auth` (24367), `qwz_assoc` (24860), `qwz_run` (24937). Кадры auth/assoc request строит net80211, они уходят через `qwz_tx` (520): mgmt → `qwz_mac_mgmt_tx_wmi` (23778), данные → `qwz_dp_tx` (23487).

| # | Шаг qwz | Сообщение | Ждём | qwz.c |
|---|---|---|---|---|
| 1 | vdev_set_param BEACON_INTERVAL = ni_intval | WMI VDEV_SET_PARAM | кредит | 24385 |
| 2 | mgmt rate (recalculate_mgmt_rate): vdev_set_param MGMT_RATE / BASIC rates | WMI VDEV_SET_PARAM | кредит | 24394 |
| 3 | **VDEV_START** на канале BSS (wmi_channel: freq, band_center, mode 11NG/11NA, maxpower) — до PEER_CREATE, иначе прошивка падает (комментарий 24397–24404) | WMI `VDEV_START_REQUEST_CMDID` + TLV `VDEV_START_REQUEST_CMD` + `CHANNEL` | событие `VDEV_START_RESP` (vdev_setup_done, 10600–10619), таймаут как в qwz (21842) | 22051, 21907, 18610 |
| 4 | Повтор mgmt rate (WCN сбрасывает basic rates при vdev start) | WMI VDEV_SET_PARAM | кредит | 24416 |
| 5 | **PEER_CREATE** (vdev 0, MAC AP, type DEFAULT) | WMI `PEER_CREATE_CMDID` + `PEER_CREATE_CMD` | HTT T2H `PEER_MAP`/`PEER_MAP2` (0x3/0x1e) → peer_id, ≤3 с | 23749, 22648–22692, 17491, 13169–13193 |
| 6 | PEER_SET_PARAM DEFAULT_ROUTING = DP_RX_HASH_ENABLE \| (reo_dest << 1), reo_dest = mac_id + 1 | WMI `PEER_SET_PARAM_CMDID` | кредит | 23247 |
| 7 | rx_tid_setup для TID 0..NON_QOS (17): REO queue descriptor (DMA, <4 ГБ, удерживать), `PEER_REORDER_QUEUE_SETUP` | WMI + DMA qdesc | кредит; REO status при update | 23256, 23099, 22761, 23922 |
| 8 | rx frag setup (дефрагментация) | — / WMI | — | 23266 |
| 9 | **AUTH** open system: кадр через `MGMT_TX_SEND` (frame в DMA, paddr + начало кадра в TLV, `TX_SEND_PARAMS`) | WMI `MGMT_TX_SEND_CMDID` | `MGMT_TX_COMPLETION` (12046); ответ AP — MGMT_RX (как в M4d) | 23778, 18247 |
| 10 | ASSOC: vdev_set_param SET_HEMU_MODE = 0, затем PEER_ASSOC (peer_assoc_prepare: basic, crypto=open, rates, phymode, ht, qos) | WMI `PEER_ASSOC_CMDID` + `PEER_ASSOC_COMPLETE_CMD` + rate TLV | `PEER_ASSOC_CONF` (10405), ≤1 с | 24891–24931, 24694, 17732 |
| 11 | assoc request — MGMT_TX_SEND; assoc response — MGMT_RX | WMI | completion + MGMT_RX | 23778 |
| 12 | RUN: PEER_ASSOC повторно (is_assoc, run=1); SMPS при HT | WMI | `PEER_ASSOC_CONF` | 24946–24977 |
| 13 | **VDEV_UP** (aid 14 бит, bssid) | WMI `VDEV_UP_CMDID` + `VDEV_UP_CMD` | кредит | 24994–25003, 18433 |
| 14 | Данные TX: TCL data ring (`tcl_data_ring`, 8332), hal_tcl_data_cmd (desc_type, bank/encap native wifi, peer/vdev id), буфер в DMA; completion в WBM release ring | DP | WBM TX completion | 23487, 23451–23465, 14617 |
| 15 | Данные RX: REO destination ring → `hal_rx_desc_wcn7850` (400 байт) + payload; undecap native wifi | DP | REO dst completion | 15807, 15599, 15252 |

Для открытой сети ключи (`VDEV_INSTALL_KEY`, 17590) не нужны. AUTHORIZE qwz для open не шлёт (878, только после 4-way handshake); в M5c1 добавлен по заданию ревьюера ([dp-rx](../notes/dp-rx.md)).

## hal_rx_desc_wcn7850 и RX_BE_PADDING0
- Сверено в 0.7.0.27 ([ref-layout-0.7.0.27](ref-layout-0.7.0.27.md)): sizeof 400; msdu_end_tag 0, msdu_end 8, rx_padding0 136, mpdu_start_tag 144, mpdu_start 152, pkt_hdr_tlv 272, payload 400. `RX_BE_PADDING0_BYTES` = 8 в qwz и в ath12k-reference.
- В M5c перед RX данных: перепроверить по **актуальному** ath12k (наша копия — снимок; в upstream раскладка `hal_rx_desc_wcn7850` менялась) и по живым кадрам. Первые N RX-дескрипторов писать сырыми, как в M4a.

## Разбиение

| Этап | Содержание | Успех | Остановка |
|---|---|---|---|
| **M5a** | Счётчики (см. ниже) + m5-symbols/ref-layout. Шаги 1–4: BEACON_INTERVAL, mgmt rate, VDEV_START на канале LINK (из скана M4d), VDEV_START_RESP. Затем шаги 5–8: PEER_CREATE → PEER_MAP, DEFAULT_ROUTING, 17 × REORDER_QUEUE_SETUP (qdesc DMA удерживать). Стоп через 2 с. | VDEV_START_RESP status 0, PEER_MAP с MAC AP и peer_id, кредиты 2/2, нет SYS_ERR | нет RESP/PEER_MAP за таймаут qwz — сырые байты, стоп |
| **M5b** | Шаги 9–13: AUTH (open) и ASSOC через MGMT_TX_SEND, ответы по MGMT_RX, PEER_ASSOC ×2 с PEER_ASSOC_CONF, VDEV_UP. Кадры auth/assoc собирать по 802.11 (числа из net80211 — ISC, только числа). | auth resp status 0, assoc resp status 0 + AID, 2 × PEER_ASSOC_CONF, MGMT_TX_COMPLETION status 0 | отказ AP, нет completion — сырые байты, стоп (deauth не шлём) |
| **M5c** | Шаги 14–15: один кадр данных TX (например, ARP/DHCP DISCOVER) через TCL, completion из WBM. RX из REO dst: сырые дескрипторы + разбор hal_rx_desc_wcn7850. | TX completion OK; ≥1 RX-кадр от AP с правильными смещениями | неверный дескриптор — сырые байты, стоп |

## Пассивные счётчики (п.2 задания, войдут в сборку M5a)
- **Занятость CE2.** На каждой итерации опроса: `(status writeback − consumer) mod size`, где writeback — продюсер, читаемый из `s->ce_mapping.cpu + status->writeback`. Хранить максимум, отметку времени и пару индексов при максимуме. Отдельно — максимум «размещённых, но не забранных» RX-буферов (`rx->posted`).
- **Интервал опроса.** Разность BootMilliseconds между итерациями цикла M3bRun. Хранить максимум и этап (stage), где он был, и отдельно максимум внутри окна скана (M4dWait).
- Никаких действий по счётчикам: только ETW в конце этапа (M4dStop/M5aStop) и раз в 1 с в режиме ожидания.
