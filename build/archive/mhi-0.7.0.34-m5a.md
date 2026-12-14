# Прогон 0.7.0.34 (M5a1), 2026-12-10 22:15, oem61.inf

Холодный старт: загрузка 22:14:31, предыдущий прогон 21:31. Запуск один. Трасса:
`build/wdi-0.7.0.34-m3b-manual.{etl,xml,stages.txt,console.log}`: 2216 событий, потерь нет.
Отключение: стадия M5aWait → M5aStop Outcome=Done. M2OpenResult Status 0x0, DMA удержан
(PowerOffRequired=1). Откат: `-Rollback -PublishedInf oem61.inf`.

## Итог: успех M5a1
| Шаг (qwz_auth) | Время | Результат |
|---|---|---|
| START_SCAN world (24 канала) | 55.277 | COMPLETED reason 0 за 2504 мс, 22 beacon, LINK 2 ×2, LINK 5 ×2 |
| Выбор «Xiaomi_11» | 57.796 | 2 кадра в первом скане, повтор не нужен; взят SNR 56 |
| VDEV_SET_PARAM BEACON_INTERVAL = 100 | 57.796 | отправлен, кредит есть |
| MGMT_RATE / BEACON_RATE = 0x10000003 | 57.796 | отправлены |
| VDEV_START_REQUEST | 57.797 | отправлен |
| VDEV_START_RESP 0x5001 | 57.926 (+129 мс) | Status 0, vdev 0, resp_type 0 |
| MGMT_RATE / BEACON_RATE повторно | 57.926 | отправлены |
| Пассивно 2 с | до 59.914 | SYS_ERR 0, HostEvents 0 |

## Выбранная BSS: не 2,4 ГГц
- SSID «Xiaomi_11», BSSID XX:XX:XX:XX:XX:XX (локально администрируемый, случайный MAC телефона).
- **5220 МГц, канал 44**, а не 2,4 ГГц, как ожидалось. На 2,4 ГГц кадров с этим SSID нет.
- Beacon interval 100, capinfo 0x1121.
- Скорости 8c 12 98 24 b0 48 60 6c (только OFDM, базовые 6/12/24), ERP IE нет.
- HT cap: len 26, info 0x09EF (CBW20_40 = 1), rxmcs[0] = 0xFF. HT op: len 22, primary 44, htop0 0x05 (SCA | CHW).

Решение по qwz/net80211 (M5aDecision):
- HT: supports_ht = 1, chan40 = 1, SCO = SCA → режим **11NA_HT40** (6), mhz 5220, центр 5230;
  info 0x806 (mode 6 | ALLOW_HT; PASSIVE нет, так как канал 44 < 52).
- abg 11A; согласованные скорости совпали с IE; минимальная базовая = 12 (6 Мбит/с).
  Код 0x10000003 (OFDM_6M, преамбула OFDM). Вопрос SP/LP здесь не возникает.
- pref tx/rx streams 2/2, mbssid_flags NON_MBSSID_AP.

## VDEV_START_RESP (сырые байты WmiRx)
```
01500000 00280038 | 0 0 0 0 | 3 3 1 2 2 | 13 FF 0 0 0
```
- Длина TLV **56 байт**: больше, чем у qwz (36) и ath12k (40).
- Первые 36 байт по qwz: chain_mask 0x3, smps_mode 3, mac_id 1 (радио 5 ГГц), cfgd tx/rx 2/2.
- Хвост +36 = 0x13 (19; в ath12k это max_allowed_tx_power), +40 = 0xFF, дальше нули. Не разбирается.

## После VDEV_START
- 19 MGMT_RX, все 5220 МГц: LINK 5 каждые ~100 мс (SNR 50–51), Xiaomi_11 ×5 (SNR 50–54), XX:XX:XX:XX:XX:XX ×2.
  Радио стоит на канале vdev.
- 0x4011 ×1 (57.800) = WMI_PDEV_HW_MODE_TRANSITION_EVENTID по скрипту ([m4-symbols](../m4-symbols.md), таблица «WMI события по id»), после
  SET_HW_MODE_RESP 0x4010. Не разбирается, сырые байты в WmiRx.
- 0x1D011 DIAG ×50, 0x4002 CHAN_INFO ×2. Не разбираются.
- Кредиты WMI: в конце 1 из 2. Кредит за последний BEACON_RATE не вернулся за 2 с, хотя CE TX
  завершён (M4TxCompletion AllComplete=1, posted 29). Ошибкой не считаю, но это замечание.

## Пассивные счётчики (стадия ≥ M4bSend)
- CE2 max backlog **1** запись (стадия 16, M4bSend); во время скана и M5a не больше.
- Максимальный интервал между проходами опроса **26 мс** (стадия 17, M4cSend).
- В скане M4d2 и M5a: хост не отставал.

## Вопросы ревьюеру
1. «Xiaomi_11» вещает на 5 ГГц ch 44 HT40+, а не на 2,4 ГГц. Продолжаем M5a2 на этой BSS или владелец
   переключит точку доступа на 2,4 ГГц? Выбор в коде не привязан к диапазону.
2. VDEV_START_RESP: длина 56 байт. Достаточно читать первые 36 байт по qwz и логировать хвост?
