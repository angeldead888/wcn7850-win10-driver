# 0.7.0.53 / oem79.inf — M7-3 (упорядоченное отключение): пройден

Прогон 12.12.2026 22:13–22:19, после обесточивания (выключение 21:10, загрузка 21:14). Команда:
`run-m3b.ps1 -Version 0.7.0.53 -Stage m7-3 -WaitSeconds 360 -Wpa -PingTarget gateway -PingCount 300`.
Трассы: `build/wdi-0.7.0.53-m7-3-manual-*`, вывод — `build/run-0.7.0.53-out.txt`. До gate: `build/ap-check-0.7.0.53.txt`
(MATCHES, канал 44, HT40+, CCMP, ieee80211w 0, rekey 60; строки PSK-MISMATCH в хвосте — 14:27 UTC, старые).

**Проводной канал ПК ↔ ноутбук упал во время прогона:** в 22:13 SSH работал, в 22:20 адаптер «Ethernet» (Realtek, ICS
192.168.137.1) — Disconnected, ssh: connection timed out, ping 192.168.137.2 — нет ответа. В журнале System ничего нет.
Ping по Wi-Fi до шлюза точки шёл до 22:19:00 (300/300), то есть ноутбук жил минимум до этого времени. Ничего не исправлял.
Канал восстановлен владельцем; хвост снят в 23:07 (через 48 мин после отключения, покрывает и отметку «через 2 мин»), `build/ap-0.7.0.53.log`.

## Итог против критериев
| Критерий | Результат |
|---|---|
| «deauthenticated» в ap.log; потом нет «not associated STA» / «group key handshake failed» | да: точка приняла deauth reason 3, «IEEE 802.11: deauthenticated», DEL_STATION; дальше 13 смен GTK без станции, обеих строк 0 |
| Все шаги M7Stop со статусом 0 | да: StopData, Deauth (статус MGMT_TX 0), PeerDelete, PeerUnmap, PeerDeleteResp, VdevDown, VdevStop, VdevStopped |
| PEER_UNMAP, PEER_DELETE_RESP, VDEV_STOPPED получены | да, все совпали (Matches 1), чужих 0, неразобранных 0 |
| Итого ≤ 9 с | 12 мс по меткам ETW (22:19:24.268 → .280); поле Ms = 0 у всех шагов: BootMilliseconds = KeQueryInterruptTime / 10000, шаг ~15,6 мс |
| ping ≥ 297/300 | 300/300, мин 2, ср 17, макс 898 мс (22:16:15.401; ближайшие RekeyInstalled 22:15:26.8 и 22:16:26.8) |
| ≥ 4 смен GTK | RekeyInstalled 5, все status 0; DropReplay 0 |
| Стоп: SYS_ERR; тайм-аут PEER_DELETE_RESP / VDEV_STOPPED | SysErrEvents 0; StopStepTimeout нет |

Окно: связь установлена 22:13:54, стоп KeysOk 22:19:24 (330 с). Затем M7Disconnect, TxClose/SetLink(FALSE), M5cDiag.

## Отключение (ETW, порядок как в коде)
- M7StopData: Pending 0, InFlight 0 до и после — в TCL ничего не было.
- Deauth: кадр `C0000000 XXXXXXXXXXXX XXXXXXXXXXXX XXXXXXXXXXXX 0000 0300` (DA = BSSID, SA = станция, reason 3).
  MGMT_TX_SEND 72 байта, desc_id 2; M7DeauthCompl через 2 мс: Status 0, PdevId 1, PpduId 777, AckRssi −29 (точка подтвердила приём ACK).
- PeerDelete (`02600000 0C006200 00000000 XXXXXXXX XXXX0000`) → через 6 мс HTT **PEER_UNMAP2** (тип 0x1F):
  raw `1F000200 XXXXXXXX XXXX0000 03000000`, peer id 2 = peer id PEER_MAP. Сразу за ним PEER_DELETE_RESP (vdev 0, BSSID).
- VdevDown и VdevStop отправлены (кредит WMI на VdevStop 0, потом вернулся). VDEV_STOPPED (vdev 0) пришёл через 4 мс.
- M7StopSummary: Result Done, DeauthsFromAp 0.
- DMA, очереди REO, ключи, QMI/MHI, Bus Master не трогались. После этапа M5cDiag и R0 читаются как раньше.

## Пассивно: mpdu_start (первые 20 кадров данных)
Окно 1 — байты 44..59 (info4, info5, info6, frame_ctrl, duration); окно 2 — байты 80..95 (addr4, qos_ctrl, ht_ctrl, info7).
- Кадры 1–4 (EAPOL 4-way): info4 = 0x...DF (FCTRL_VALID 1, **QOS_CTRL_VALID 1**). frame_ctrl в mpdu_start =
  **0x0288 / 0x4288** (QoS Data, бит 0x80 есть). qos_ctrl = 0x0007 (TID 7, кадры 1–3) и 0x0000 (кадр 4, TID 0); tid дескриптора совпадает.
- Кадры 5–20 (seq 2310–2326): frame_ctrl 0x6208 (Data без QoS, FromDS, MoreData, Protected), info4 0x...5F (QOS_CTRL_VALID 0),
  qos_ctrl 0, tid дескриптора 0. Вероятно, это буферизованные групповые кадры (MoreData): addr1 в окно не попал.
- **Причина M7Tid0 = 0 найдена:** FrameControl в событиях — это `f->fc` из `WcnRxDecode`. Сначала поле берётся из mpdu_start
  (rx_m5c.c:160), потом перезаписывается полем из заголовка native wifi в буфере (rx_m5c.c:174), а там QoS уже снят (0x0208).
  Бит QoS есть в mpdu_start frame_ctrl и в info4 QOS_CTRL_VALID. Код не менял (по заданию).

## После прогона
PMK в трассе нет (проверка run-m3b), `WpaKey` удалён, маркер на месте. Устройство oem79, код 0 (OK).
DMA удержан: **перед следующим прогоном ПК обесточить**.
Все критерии M7-3 выполнены.

## Лог точки (снят 23:07, часы ноутбука на ~8 с впереди ПК)
- 19:14:02 UTC AP-STA-CONNECTED XX:XX:XX:XX:XX:XX (ПК: связь 22:13:54).
- 19:19:32.835 RX fc=0xc0 stype=12 от XX:XX:XX:XX:XX:XX, ssi −38 → `mgmt::deauth`, `deauthentication: STA=… reason_code=3`,
  AP-STA-DISCONNECTED; 32.852 `IEEE 802.11: deauthenticated`, MLME-DEAUTHENTICATE.indication(…, 3), DELETEKEYS;
  32.860 DEL_STATION Success (ПК: Deauth 22:19:24.268–.270).
- Далее смены GTK каждые 60 с (19:19:35, 19:20:35, …) — станции нет, «not associated STA» 0, «group key handshake failed» 0 до 20:07 UTC.
