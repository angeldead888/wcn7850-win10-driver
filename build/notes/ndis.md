# NDIS 802.3 (M5c3, с 0.7.0.41)

- `Initialize` ждёт `started` до 20 с: MAC из WMI_READY или конец потока. Отказ до DMA — код 10, как раньше (gate: `M2OpenResult` 0xC0000021).
- Вся работа с картой — один поток `RunMhiOpen`. `StopAndWait` (Halt, отказ Initialize) ждёт его завершения, потом PoClearPowerRequest и прерывания.
- DMA и BAR при Halt не освобождаются. Bus Master не трогать никогда (решение ревьюера). Повторный запуск в том же цикле питания отвергают маркер и EE ≠ 0.
- CheckForHang/Reset = NULL: в документации WDK оба необязательны, Reset нужен только вместе с CheckForHang.
- Native wifi → 802.3 (`WcnRxToEthernet`): длина заголовка по frame control снятого заголовка: 24, +6 addr4, +2 QoS, +4 HTC (QoS + order); предел 30 (DP_MAX_NWIFI_HDR_LEN ath12k). Карта даёт 24 (FC 0x0208). Расхождений раскладки нет ([m5c3](../archive/ref-layout-m5c3-0.7.0.41.md)).
- Прогон 0.7.0.41: `Initialize` 689 мс, ProblemCode 0. Отказ на OID 0x10117, 0x10300, 0x1021A запуску не мешает ([отчёт](../archive/mhi-0.7.0.41-m5c3-1.md)).
- С 0.7.0.42: поток бессрочный, link up после AUTHORIZE (`SetLink` — единственное место). Приём: один NBL с копией, `NDIS_RECEIVE_FLAGS_RESOURCES`, на отдельном стеке (`KeExpandKernelStackAndCallout`): рабочий поток занимает около 10 из 24 КБ. Pause ждёт через rundown protection.
- `WcnSsid` (REG_SZ в ключе адаптера): нет значения или не 1–32 байта — отказ до DMA. Фильтр и SSID — `src/ndis_m5c.c`, тест `tests/ndis.c`.
- Код передачи 0.7.0.40/41 сохранён в `build/src-0.7.0.41/` для шага 3. `ShutdownEx` в ETW не пишет.
- С 0.7.0.43 передача работает: DHCP и ping 20/20, 209 кадров с завершением OK, эхо своих broadcast/multicast точка возвращает и драйвер отбрасывает 1:1 ([отчёт](../archive/mhi-0.7.0.43-m5c3-3.md)).
- Halt проверен на железе (шаг 4): Disable даёт код 22, поток завершается за миллисекунды, DMA остаётся. Enable без обесточивания отказывает по EE=2 (AMSS), до проверки маркера ([отчёт](../archive/mhi-0.7.0.43-m5c3-4.md)).

## 0.7.0.65 · H2, проверено на моделях
Pause закрывает передачу под tx_lock до ожидания RX. Restart открывает после восстановления rundown. Send держит блокировку на один NBL, при отказе восстанавливает очередь из копии в адаптере. До выхода команда не опубликована в TCL. OidSet отклоняет неподдерживаемое питание без остановки потока, длина lookahead ограничена MTU, ifInDiscards исключает ошибки. tests/h2-extract.ps1 берёт функции обеих версий без ручной копии. [Протокол](../archive/m3b-test-0.7.0.65/baseline.txt).
