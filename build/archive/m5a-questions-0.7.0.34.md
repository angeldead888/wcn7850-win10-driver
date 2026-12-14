# M5a (0.7.0.34): вопросы до написания кода

Сверено с qwz (строки qwz.c): VDEV_START (21907–22042, 18610–18699, канал 18523–18573), mgmt rate (24327–24364, 22525–22591), min basic rate (net80211-ieee80211.c:1056–1078). Код M5a не писался, версия 0.7.0.34 не собиралась. Пароли сети в файлы не вносятся.

## Уже определено по qwz (сомнений нет)
- VDEV_START: vdev 0, dtim_period = ic_dtim_period = 1 (net80211-ieee80211.c:190), beacon_interval = ic_lintval = 100 (там же, :188), а не интервал AP. bcn_tx_rate 0, noa 0. preferred tx/rx streams = num_tx/rx_chains. flags = LDPC_RX_ENABLED. В прошивке установлен бит MBSS, поэтому mbssid_flags = NON_MBSSID_AP (21740–21746), tx_vdev 0. ssid не передаётся (только для AP).
- WMI_CHANNEL: mhz = band_center_freq1 = частота BSS, freq2 = 0, min_power 0, max_power = max_reg_power = 20, ant 0, PASSIVE при канале ≥ 52. ht40plus qwz не ставит никогда.
- Ожидание VDEV_START_RESP — 1 с (21842); txbf_conf — пусто (21856).
- Шаг 1 (BEACON_INTERVAL) = ni_intval из beacon (offset 8 тела, LE16); шаги 2 и 4 — MGMT_RATE и BEACON_RATE одним кодом.
- Mgmt rate: минимальная BASIC-скорость из IE 1 + IE 50; если BASIC нет — 1 Мбит/с на 2,4 ГГц. На каналах 2,4 ГГц qwz ставит преамбулу CCK для любой скорости (флаг CCK у всех 2G-каналов, qwz.c:11094), в том числе для OFDM 6M.

## Вопросы
1. **Режим канала (allow_ht, MODE_11NG_HT20/HT40, 11G/11B).** qwz опирается на `ieee80211_node_supports_ht(_chan40)`, `IEEE80211_NODE_ERP`, `ni_htop0` из net80211. Файлов `ieee80211.h`, `ieee80211_node.c/.h`, `ieee80211_input.c` в build/m2-reference нет. Сводка из upstream неполная: файлы обрезаны, значений HTCAP_CBW20_40 / HTOP0_CHW / SCO нет, условие ERP не найдено. Варианты:
   - (а) добавить эти 4 файла net80211 (ISC) в m2-reference с SHA-256 в SOURCE.txt и повторить логику qwz точно — **предлагаю**;
   - (б) в M5a фиксировать HT20: если в beacon есть HT Cap (IE 45), то MODE_11NG_HT20 + ALLOW_HT, иначе 11G при OFDM-скоростях и 11B без них; 40 МГц не использовать, IE писать в ETW сырыми.
2. **Короткая преамбула.** В qwz она зависит от `IEEE80211_F_SHPREAMBLE` до ассоциации. Предлагаю длинную (LP). Если минимальная BASIC-скорость — 2/5,5/11 Мбит/с, писать это в ETW (для 1 Мбит/с разницы нет).
3. **Выбор BSS «Xiaomi_11».** Предлагаю скан M4d2 (24 канала world), из всех beacon/probe response с точным SSID взять кадр с наибольшим SNR. Если сеть не найдена — стоп после COMPLETED, VDEV_START не шлём. Повторять скан при неудаче? (В 0.7.0.33 LINK 2 на 2437 один раз не был пойман.) Предлагаю один повтор.
4. **Объём M5a.** По плану это шаги 1–8: VDEV_START → PEER_CREATE/PEER_MAP → DEFAULT_ROUTING → 17 × REORDER_QUEUE_SETUP с REO qdesc в DMA. Предлагаю разбить: **M5a1** — шаги 1–4 (VDEV_START + RESP) и пассивные счётчики CE2/интервала опроса; **M5a2** — шаги 5–8. Так первый прогон проверит только VDEV_START.
