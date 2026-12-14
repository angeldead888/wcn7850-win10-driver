# DP: передача через TCL и пополнение refill (M5c2, 0.7.0.40)

- qwz_dp_tx (23487): кольцо TCL1 (id 24, HP 0xA46000 в словах) → запись hal_tcl_data_cmd 32 байта → завершение в WBM2SW0 (id 128). RBM SW0 = 5.
- Запись: адрес | RBM<<8 | desc_id<<12 (msdu_id<<2); info1 = метаданные<<16 (1: vdev 0); info2 = длина; info3 = TID_OVERWRITE, TID 16 маскируется до 0; info4 = hw_peer_id | ast_hash<<20 из PEER_MAP2.
- Банк 0 (0xA4408C) = 0x4A02: native wifi, INDEX_LOOKUP, ADDRY, VDEV_ID_CHECK (14274, 14241). Тип шифрования в банке 0, как в qwz. В локальных ath12k битов банка нет.
- Метаданные TCL: qwz V1 и ath12k V2 расходятся раскладкой; для vdev 0 / pdev 0 значение одно (1). При vdev ≠ 0 — разобраться.
- Кадр native wifi: 802.11 без QoS (24 байта, to DS, addr3 = DA) + LLC/SNAP. QoS-заголовок qwz срезает (23399).
- Завершение: источник — info0[2:0] (info0 по смещению 8), `hal_wbm_rel_src_module`, qwzreg.h:9537: 0 TQM, 1 RXDMA, 2 REO, **3 FW**, 4 SW. От TQM — причина в битах 18:13, от FW — HTT status в 16:13; в обоих 0 = передан. **Source 3 — это всегда FW, не TQM** (в отчёте 0.7.0.45 «TQM/FW» — неточность). На железе бывают оба: в трассе 0.7.0.43 из 50 завершений 44 от TQM, 6 от FW. CC для TX-колец в qwz выключен.
- Refill: каждый взятый буфер возвращается с тем же cookie на позицию head, hp-слот в словах. [Раскладки](../archive/ref-layout-m5c2-0.7.0.40.md)
- Подтверждено прогоном 0.7.0.40: DISCOVER принят точкой, завершение от FW (источник 3, статус 0), OFFER через 237 мс. Точка возвращает наш broadcast с SA = наш MAC — эхо надо отбрасывать.
- С 0.7.0.43 (`src/tx_m5c3.c`, тест `tests/tx3.c`): 64 слота по 2048 байт, cookie = слот 1–64 << 2. Завершение принимается, только если совпали и cookie, и адрес буфера из первых двух слов записи WBM; иначе сырой лог и стоп. qwz такие записи молча пропускает. Статус FW 5 (MEC_NOTIFY) буфер не освобождает.
### M8-1 · 14.12.2026 · очередь TX
- [qwz.c](../m2-reference/qwz.c) 23710–23714, 581–603, 14697–14702. На tx_ring_size − 1 выставляется qfullmsk, oactive останавливает выборку из if_snd. После завершений при пустой маске очередь запускается снова.
- [NDIS Send](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ndis/nc-ndis-miniport_send_net_buffer_lists) сохраняет порядок. Минипорт владеет ожидающими NBL до завершения, защищает очередь от гонок и возвращает каждую NBL один раз вне tx_lock.
- [CancelSend](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ndis/nc-ndis-miniport_cancel_send) удаляет все ожидающие NBL с совпавшим NDIS_GET_NET_BUFFER_LIST_CANCEL_ID и завершает их с SEND_ABORTED. При отключении используем REQUEST_ABORTED.
- [Pause](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ndis/nc-ndis-miniport_pause) отклоняет новые отправки с PAUSED и завершает ожидающие до возврата. [HaltEx](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ndis/nc-ndis-miniport_halt) останавливает обработку до освобождения контекста. В M8-1 ждём также завершений, уже вынесенных из-под блокировки.
