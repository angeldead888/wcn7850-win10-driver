# WMI: pdev, список каналов, caps, VDEV_CREATE (M4b, M4c)

- M4b (0.7.0.28), сверка скриптом `tools/ref-layout.ps1 -Set m4b` ([таблица](../archive/ref-layout-m4b-0.7.0.28.md)): структуры PDEV_SET_PARAM (16), DFS_PHYERR (8), SCAN_CHAN_LIST (16) + `wmi_channel` (28; в ath12k — `ath12k_wmi_channel_params`), LRO (80), PPDU_STATS_CFG (4), все маски и id совпадают. pdev_id везде 0 (single pdev, qwz.c:9906). PPDU_STATS шлётся дважды (num_rxmda_per_pdev 2), маска pdev 1 и 2. World-список: 2,4 ГГц активные `ALLOW_HE | 11NG_HT20`, 5 ГГц `ALLOW_HE | PASSIVE | DFS | 11NA_HT20`; `allow_he` перекрывает HT/VHT (else-if). Мощность 0/40/40, `reg_info_2` = 40<<8. Длина ARRAY_STRUCT = 28·n − 4, как в qwz.c:17043. LRO: `lro_enable` 0, сиды случайные.
- Не входит в M4b, но есть в qwz_mac_op_start между MESH_MCAST и SCAN_CHAN_LIST: `qwz_set_antenna` (qwz.c:21677) — PDEV_SET_PARAM TX_CHAIN_MASK и RX_CHAIN_MASK. В плане M4 пропущен; кандидат на M4c.
## M4c (0.7.0.31)
- pdev caps из SERVICE_READY_EXT (qwz.c:9734-10278): первый ARRAY_STRUCT — hw modes, второй — mac_phy; выбор режима по приоритету от SINGLE; все phy выбранного режима идут в pdev 0, полосы объединяются по OR, маски берутся от последнего phy (маска 5G важнее 2G).
- Кадр 0.7.0.30: режимы 0/5/8. Режим 8 >= HW_MODE_MAX: qwz читает его приоритет за границей массива, ath12k пропускает (wmi.c:4743); мы пропускаем. Выбран режим 5 (DBS_OR_SBS), маска phy 3, полосы 3, цепи 3/3.
- Мощность из SERVICE_READY: hw_min 0, hw_max 69; TXPOWER = MIN(MAX(min,40),max)*2 = 80. Бит 253 (MBSS) установлен, поэтому mbssid_flags = 0.
- wmi_vdev_create_cmd у qwz и ath12k — 48 байт, включая vdev_stats_id_valid/id. RTS 2312 = IEEE80211_MAX_LEN (net80211, ISC, взято только число).
