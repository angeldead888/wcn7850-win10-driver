# Прогон 0.7.0.37 (M5b), 11.12.2026 09:46, oem63.inf — успех

Один запуск после обесточивания. Gate: 0xC0000021, InitialEe 0, DMA нет. Потерянных событий ETW 0.
ETL SHA-256 D0C402EF3A0415F53FDC460D2AB93798A11BC6F4F4D4B1E77DBDC7352CDF87A7.

| Время, с | Шаг | Результат |
|---|---|---|
| 47.4622 | M5bTxBlock | 512 байт @0x9787E000, пересечений нет |
| 47.4624 | AUTH отправлен | TX completion status 0 через 3 мс, ack rssi −40 |
| 47.4672 | ответ AUTH | algo 0, seq 2, status 0, SNR 55 |
| 47.4672 | HEMU_MODE 0, PEER_ASSOC (новый) | CONF через 4 мс |
| 47.4706 | ASSOC_REQ (89 байт, с QoS Capability) | TX completion status 0, ack rssi −41 |
| 47.4865 | ответ ASSOC | status 0, AID 1 (0xC001), capinfo 0x1121, HT cap 0x09EF, MCS 0–15 |
| 47.4865 | PEER_ASSOC (run) | CONF через 1 мс, phymode 6 (11NA_HT40) |
| 47.4877 | MIMO_PS_STATE, VDEV_UP | отправлены |
| 49.4998 | M5bStop | Done, 7/7, Deauths 0, Malformed 0, RxErrors 0 |

M2OpenResult Status 0, SYS_ERR 0. После VDEV_UP за 2 с — 100 MGMT_RX, 71 DIAG (0x1D011), deauth нет.

## Кредиты WMI
- 53 ожидания, тайм-аутов 0, максимум 6 мс. Порог 1 с не превышен.
- У первой команды M5b (AUTH) кредит вернулся сразу (< 1 мс), перед AUTH было 0. К ответу точки уже 2/2.
- В конце снова 1/2: после VDEV_UP вернулся один кредит из двух за 2 с. Причина не установлена; картина как в 0.7.0.34 и 0.7.0.35.

## Не проверялось
Обмен данными (M5c): PEER AUTHORIZE, TCL, REO, EAPOL/DHCP не выполнялись. Подтверждён приём кадров AUTH/ASSOC точкой
(ответы со статусом 0); удержание связи дольше 2 с не проверялось.

## Состояние
DMA удержан (PowerOffRequired=1), маркер восстановлен. **Нужно обесточивание.**
Откат: `-Rollback -PublishedInf oem63.inf`.
