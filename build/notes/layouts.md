# Раскладки структур: расхождения qwz и ath12k

- M4a, сверка qwz и ath12k ([отчёт](../archive/m4a-ref-check-0.7.0.27.md), [таблица](../archive/ref-layout-0.7.0.27.md)). Совпадают: структуры SRING_SETUP (52 байта) и RX_RING_SELECTION_CFG (68 байт), маски полей, id HTT 0xB/0xC, типы и номера HTT-колец. `hal_rx_desc_wcn7850` = 400 байт (смещения 0/144/272), это же `hal_desc_sz`; комментарий qwz «512» неверен. Расходятся: размер mac_buf (2048 у qwz, 4096 у ath12k), размер refill (4096 у qwz, у ath12k берётся из профиля), номер RXDMA2SW0 (0xB9 и 0xBA — внутренний слот rdp/wrp), маска PRE_FETCH (на байты не влияет).
- Сверка ath12k ([ref-layout-m5a2](../archive/ref-layout-m5a2-0.7.0.35.md)): DP_BA_WIN_SZ_MAX 1024 (те же 3 ext),
  rx_bitmap 9 слов вместо 8 — сдвиг полей после него; хост пишет только 0..15, они совпадают.

Таблицы смещений: M5 — `../ref-layout-m5*.md`, M4 и раньше — `../archive/ref-layout-*.md`. Пересчёт: `tools/ref-layout.ps1 -Set <набор>` (нужен ISO, см. [build.md](build.md)).
