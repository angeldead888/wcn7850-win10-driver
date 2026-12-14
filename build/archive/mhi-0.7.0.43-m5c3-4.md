# 0.7.0.43 / oem69.inf: M5c3 шаг 4 (Disable/Enable) — успех (11.12.2026 17:22)

Без сборки, в том же цикле питания, что и шаг 3 (загрузка 17:14:30). По одному вызову `pnputil /disable-device` и `/enable-device`.

| Проверка | Результат |
|---|---|
| Disable, 17:22:05.7 | rc 0 за 52 мс, код 22, BSOD нет |
| Поток завершён | `M5cStop Outcome=Cancelled Success=1`, `M2OpenResult`, затем `HaltDmaRetained` (пишется только после ожидания потока) |
| DMA удержан | `HaltDmaRetained DmaRetained=1`, `M2DmaRetained` по всем областям; `InterruptsReleased` (ISR 7978, DPC 7965) |
| Enable, 17:22:26.8 | rc 0, код 10, `NdisInitialize 0xC0010011` за 0 мс, без DMA и без потока |
| Дампы, ошибки System | нет |

## Что видно
- К моменту Disable: link up 359 с, 354 записи приёма, RxErrors, deauth, SYS_ERR 0.
- Отказ при Enable дал не маркер, а более ранняя проверка: карта всё ещё в AMSS (EE=2, MHISTATUS 0x201), `MhiOpenUnavailable`. Маркер на месте, до него дело не дошло.
- При Enable PCI Command = 0x6: память и Bus Master включены (драйвер их не трогает, это Windows). Прошивка жива, может писать в удержанную память — **обесточивание обязательно**.

## Не проверено
- Pause под нагрузкой, Halt при внезапном извлечении, сон.

Трассы: `wdi-0.7.0.43-step4-disable.*`, `wdi-0.7.0.43-step4-enable.*`.
