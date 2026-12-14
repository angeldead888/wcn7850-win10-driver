# DP: приём данных через REO (M5c1, 0.7.0.38)

- Путь: hp кольца REO2SW1–4 (id 1–4) в слове после кольца (в 32-битных словах) → запись 32 байта → cookie → буфер refill → tp в регистр head+4. qwz.c:15807.
- VA из записи (аппаратный cookie conversion) не используем: SPT нулевой. qwz при плохом VA тоже ищет по cookie, мы дополнительно сверяем адрес.
- hal_rx_desc_wcn7850: msdu_end @8, mpdu_start @152, кадр @400 + l3 pad (RX_BE_PADDING0 8, qwz = ath12k, [таблица](../archive/ref-layout-m5c1-0.7.0.38.md)). Подтверждено прогоном 0.7.0.39: кадр с 400, комментарий qwz о 512 к нам не относится. Прошивка забирает все 4095 буферов refill сразу, при долгой работе нужно пополнение.
- Порядок проверок qwz (15619–15660): msdu_done → fc_valid → addr1 ..:84:e1 (сообщения прошивки) → чужой unicast → длина → биты ошибок info13. Decap задан native wifi: заголовок 802.11 24 байта, затем LLC/SNAP.
- AUTHORIZE (0x3) в qwz шлётся только после 4-way handshake (qwz.c:878); для открытой сети не шлётся вовсе. У нас — по заданию ревьюера.
- Кольца ошибок: REO2SW0 (id 0) и WBM2SW3 (id 131) только смотрим.
- ADDBA Request точки (раз в секунду, TID 0): в qwz отвечает хост после перенастройки очереди REO (qwz.c:24735); у нас не реализовано ([0.7.0.38](../archive/mhi-0.7.0.38-m5c1.md)).

## Защищённые кадры (M6, 0.7.0.46)
- **LLC по смещению 0** от конца заголовка 802.11: карта снимает заголовок CCMP и MIC, бит PROTECTED в заголовке остаётся. Прав ath12k (dp_rx.c:988), qwz ждёт 8 байт CCMP (qwz.c:15524). Проверено только на multicast; unicast не видели.
- Multicast пришёл кольцом 1 без QoS, unicast (EAPOL, открытый) — кольцом 4, TID 6.
- Decrypt status, msdu_end info14[12:10]: **0 OK, 1 UNPROTECTED, 2 DATA_ERR, 3 KEY_INVALID, 4 PEER_ENTRY_INVALID, 5 OTHER**. Открытый EAPOL — 1; обычные данные с 1 после установки ключей отбрасывать.
- mpdu_start @152: PN по +12, LE, 6 байт, остальные 10 — нули (у multicast видели 1, 2, 3); info2[5:2] ENC_TYPE 6 = CCMP, 7 = открыто; info4 бит 9 — PN и key id верны, бит 18 — кадр был шифрован; info5[7:0] (+48) — key id, сам номер (1 у GTK idx 1), хотя qwz называет его октетом из IV.
- В A-MSDU решение по PN принимается по первому MSDU и действует на остальные того же кольца. Проверка — `src/rx_pn.c` (5a, в драйвер не подключена).
- Время эфира: msdu_end +96 — старшие 32 бита, +104 — младшие (смещения 104 и 112 дескриптора), 960 тактов на мкс (проверено по 0.7.0.46).
- ADDBA без ответа и ping через раз 116 мс — [разбор](../archive/ping-116-4.md).

## Правила PN с 0.7.0.49 (после peers-review, выводы 1–3)
- Unicast PN проверяет REO (UPDATE_RX_QUEUE с PN_CHECK на 17 очередей после PTK — qwz/Linux; у нас ещё нет, см. [reo-cmd.md](reo-cmd.md)). На хосте unicast только считаем: 4 кольца REO с хэшем меняют порядок (FreeBSD ccmp.c:381-386). Отброс 1/250 в 0.7.0.48 — по этой причине или из-за Retry, не проверено.
- Multicast — на хосте, счётчик на (ключ, слот): слот = TID из mpdu_start info2 18:15, **16 при mpdu_start info6 бит 19 NON_QOS** (qwzreg.h:11058; так net80211 FreeBSD и очередь REO non-QoS). Групповой кадр 0.7.0.46 — NON_QOS = 1.
- Retry: mpdu_start info4 бит 19 (qwzreg.h:11036), Seq — info4 31:20.

## GroupUp 0 в 0.7.0.55 — разбор по трассам 0.7.0.54 и 0.7.0.55 (13.12, без прогона)
- Баланс кадров (M5cCount в конце): 54 — 565 = 2 EAPOL открытых + 5 EAPOL шифр. + 324 unicast в Windows + 5 group в Windows + 229 эхо;
  55 — 472 = 2 + 5 + 319 + 0 + 146 эхо. Filtered, Paused, NoBuffer, EthNotData/HeaderBad/Protected/NoSnap/TooLong/Open/Unknown — 0 в обеих.
- Group по PN: 54 — 234 = PnOkGroup 229 + PnLearn 5; 55 — 146 = 141 + 5 (PnLearn 7, unicast 324 = PnOkUnicast 322 + 2). Сходится,
  если PnLearn делится так (в трассе только сумма). Судьба PnOkGroup: эхо (SA = наш MAC) — всё, кроме 5 отданных в 54; отброшенных нет.
- GroupUp 0 в 55 — не потеря: чужих group-кадров точка в этом прогоне не прислала (в Windows: Multicast 0, Broadcast 0; в 54 — 2 и 3).
- 5 кадров 54: ethertype и SA из трассы не установить: M5cRx — первые 50 кадров, заголовок — первые 5; отданные среди 50 — №13, 31, 35 (ARP), unicast или group — неизвестно.
- Не хватает: событие на отданный group-кадр (DA, SA, ethertype, первые N); PnLearn и эхо раздельно по unicast/group. Код не менялся.

## H1, 0.7.0.64: эталоны net80211 (OpenBSD, build/m2-reference)
- PN при аппаратной расшифровке: `ieee80211_input_hwdecrypt`, ieee80211_input.c:159. Повтор: `pn <= *prsc`, строка 206 (при HWDEC_SAME_PN `pn < *prsc`, 201); после принятия `*prsc = pn`, 213. Начальное значение — Key RSC из M3 или G1; при RSC 0 проходит только PN > 0. PN — LE (+12, 6 байт), без угадывания порядка.
- Слоты: unicast TID 0..15 проверяет REO (PN_CHECK, M7-4): старый номер — Candidate, пропуск со счётчиком. Слот 16 (non-QoS) и group проверяет хост: старый номер — Replay, отброс. Format закрывает свой ключ и слот до новой установки ключа.
- ADDBA delayed policy: `ieee80211_recv_addba_req`, input.c:3023. Отказ: строки 3102–3104 (`!(ic_htcaps & HTCAP_DELAYEDBA) && !(params & ADDBA_BA_POLICY)` → refuse). Ответ: 3144–3148, `IEEE80211_STATUS_REFUSED` (= 37, ieee80211.h:1020). Кадр отказа: output.c:2003–2011 — params только TID, timeout 0. Success только для immediate (BA_POLICY = 1).
