# Сверка нашего кода с выводами 19–20 peers-review (12.12.2026, код не менялся)

Эталоны — `build/notes/peers-review.md`; строки qwz — по `build/m2-reference` (пин M2), «master» — по ревизиям в peers-review. «Железо» — то, что уже видели в прогонах.

| # | Пункт | Итог | У нас (файл:строка) | Комментарий |
|---|---|---|---|---|
| 19.1 | `rx_packet_offset` и смещения RX TLV | **расходится с qwz master, совпадает с измеренным** | src/htt_m4a.h:18-19, src/htt_m4a.c:77-84, src/rx_m5c.h:14-22 | offset_valid=1; пакет 400, pkt_hdr 272, mpdu_start 144, msdu_end 0. В qwz master пакет на 512 (`hal_desc_sz`), структура 472 (qwz.c:14082-14097). Наше 400 сверено с ath12k в M4a (notes/layouts.md:3) и работает на железе с 0.7.0.38: EAPOL, дешифровка, ping |
| 19.2 | padding0 = 8 | **совпадает с измеренным** | src/rx_m5c.h:15-20 | Отдельного поля нет; смещения полей mpdu_start/msdu_end (152/8 с заголовками TLV) читаются верно на железе (адреса, PN, decrypt). Расклад qwz master с RX_BE_PADDING0_BYTES (qwzreg.h:12473) не сверялся побайтно |
| 19.3 | хвост TLV в PEER_CREATE | **совпадает** | src/wmi_m5a2.c:46, src/wmi_m5a2.h:7,19 | ARRAY_STRUCT len 8 + MLO_PEER_CREATE_PARAMS 0x3D5, как qwz.c:17502-17509 |
| 19.4 | хвост TLV в PEER_ASSOC | **совпадает** | src/wmi_m5b.c:283 | 4 пустых ARRAY_STRUCT: HE rate set, ML, EHT, ML partner (qwz.c:17880-17900 — HE с содержимым при HE; у нас HE нет) |
| 19.5 | VDEV_START до PEER_CREATE | **совпадает** | src/wmi_m5a.h:8-15; M5a раньше M5a2 (src/wdi_miniport.c:1366) | Порядок qwz 24396-24409 |
| 19.6 | listen_intval = 1 | **совпадает** | src/wmi_m5b.c:260 | peer_listen_intval = 1 в PEER_ASSOC (qwz 24473-24481). Поле Listen Interval в кадре Assoc Request = интервал маяка (src/wmi_m5b.c:83) — это другое поле |
| 19.7 | PEER_QOS | **совпадает** | src/wmi_m5b.c:225, src/wmi_m5b.h:29 | WcnPeerFlagQos всегда |
| 19.8 | TX bank | **расходится, на железе работает** | src/tx_m5c2.h:10-13, src/wdi_miniport.c:2401 | Банк 0 один раз: ENCAP nwifi, INDEX_LOOKUP, ADDRY, VDEV_ID_CHECK; ENCRYPT_TYPE = 0. qwz ставит банк на vdev с типом шифрования (qwz.c:14373-14380). Патч `build/patch-bank-0x4A32.patch` не применён |
| 19.9 | encrypt_type в каждом кадре | **расходится, на железе работает** | src/tx_m5c2.c:83, src/tx_m5c3.h:21 | В TCL-записи типа шифрования нет, ставим только Protected. qwz: без этого FW падал на первом защищённом TX (qwz.c:23558-23571). У нас 0.7.0.47–48: 136/136 и 246 TX без ошибок, SYS_ERR 0. Риск остаётся до сверки 19.8 |
| 20.1 | фильтр внутренних кадров `..:84:e1` | **совпадает** | src/rx_m5c.c:166 | addr1[4..5] = 84:E1 → Internal, как qwz 15625-15640 |
| 20.2 | `auth_flag` не ставить до 4-way | **совпадает** | src/wmi_m5b.c:225 | При RSN — NEED_PTK_4_WAY вместо AUTH; AUTHORIZE отдельно после ключей (WcnPeerParamAuthorize, src/wmi_m5b.h:28) |
| 20.3 | PERST_NO_PULL в QMI host cap | **совпадает** | src/wlfw_m2.c:172,180 | TLV 0x27 = QDSS_CFG_MISS (1<<3) \| PCIE_PERST_NO_PULL (1<<4), как ath12k `qmi_cnss_feature_bitmap` |
| 20.4 | выравнивание TX-буферов 128 | **совпадает** | src/wdi_miniport.c:2371, src/tx_m5c3.h:11 | Блок выровнен на 2048, слот 2048 байт, кадр с начала слота: адрес кратен 128 (ath12k iova_mask 127) |
| 20.5 | QMI-сегменты по отдельности, 64K | **совпадает** | src/wdi_miniport.c:568-587 | Каждый сегмент — свой буфер, выравнивание до степени двойки ≥ размера (как qwz). На железе 7 012 352 и 8 454 144 байт → выравнивание ≥ 8 МБ, значит и 64K (ath12k) выполнено |
| 20.6 | tx-credits timeout после простоя | **не применимо** | src/wdi_miniport.c:924, 1204-1241 | Один запуск на цикл питания, простоя после attach нет. Таймаут кредита (3 с) — наблюдение M4bCreditTimeout и стоп этапа, перезапуска (как AirportWCN7850) нет |

Итог: совпадает 11, расходится 3 (19.1 по qwz master — сознательно, по измерению; 19.8 и 19.9 — банк и тип шифрования, на железе пока без сбоев), не применимо 1.
