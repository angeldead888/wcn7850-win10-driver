# WMI: PEER_CREATE, PEER_MAP, DEFAULT_ROUTING, REO-очереди (M5a2)

## M5a2 (0.7.0.35): PEER_CREATE → PEER_MAP, DEFAULT_ROUTING, REO queues (qwz)
- Порядок: qwz_auth после второго recalculate_mgmt_rate вызывает qwz_mac_station_add (qwz.c:24416–24419,
  23736–23772): qwz_peer_create (22648–22692) → qwz_dp_peer_setup (23233–23268) → qwz_peer_rx_frag_setup
  (23201–23231, сообщений нет).
- PEER_CREATE (17491–17545): cmd 20 байт (vdev, MAC, type DEFAULT 0) + ARRAY_STRUCT len 8 +
  MLO_PEER_CREATE_PARAMS (0x3D5) flags 0 — обязательный хвост, иначе прошивка читает за буфером (комментарий qwz).
  Ожидание: tsleep 3 с, пока peer_id = INVALID; PEER_MAP/PEER_MAP2 принимается только для созданного MAC и
  того же vdev (13060–13096). MAP (0x3): vdev 15:8, peer 31:16 слова 0; MAC = слово 1 (LE) + младшие 16 бит
  слова 2. MAP2 (0x1E): ещё hw_peer_id 31:16 слова 2, ast_hash 15:0 слова 3.
- DEFAULT_ROUTING (param 0x13) = DP_RX_HASH_ENABLE 1 | (reo_dest << 1), reo_dest = pdev_dp.mac_id + 1;
  pdev_dp.mac_id в qwz нигде не присваивается → 0, итого 3 (mac_id из VDEV_START_RESP не используется).
- Для tid 0..16: rx_tid_setup(ba 1, ssn 0, PN none). Размер: QoS — qdesc_size(DP_BA_WIN_SZ_MAX 256) =
  128 + 3×128; tid 16 — qdesc_size(1, 16) = 128. Выравнивание HAL_LINK_DESC_ALIGN 128, память < 4 ГБ.
  qdesc_setup: заголовок owner 4 | type 8 << 4 | 0xDDBEEF << 8; rx_queue_num = tid; info0 = VLD |
  ASSOC_LNK_DESC_COUNTER 1 | AC(tid) | (ba−1) << 11 | IGNORE_AMPDU; ba 1 → 2 для QoS, RETRY только для tid 16;
  info1 = SSN 0; для QoS три ext-заголовка type 9 с 0xADBEEF/0xBDBEEF/0xCDBEEF. AC: 0,3 BE; 1,2 BK; 4,5 VI;
  остальные VO. Затем REORDER_QUEUE_SETUP (vdev, MAC, tid, адрес lo/hi, queue_no = tid, valid 1, size 1).
- Кредиты WMI: qwz ждёт кредит 3 с перед каждой командой (16811). 0x4011 = WMI_PDEV_HW_MODE_TRANSITION_EVENTID
  (скрипт m4-symbols, таблица «WMI события по id» в m4-symbols.md).
