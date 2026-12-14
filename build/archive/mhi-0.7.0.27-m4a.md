# M4a — холодный прогон 0.7.0.27: пройден

10 декабря 2026 г. ПК выключен в 16:00:42, загружен в 16:06:12. Прогон подтверждён владельцем: `run-m3b.ps1 -Version 0.7.0.27`, один запуск. Пакет установлен как `oem50.inf`. Gate (16:07): `Status=0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0`. Затем маркер M2 снят, выполнен один холодный restart, через 60 с маркер восстановлен. Потерь ETW нет, событий провайдера 424. Событий `M3bTimeout`, `M3bSendFailed`, `CeBadCompletion`, MHI SYS_ERR/RDDM нет. [Gate](wdi-0.7.0.27-m3b-manual-gate.xml) · [Хеши и подписи](package-0.7.0.27.txt)

| Точка | Результат |
|---|---|
| M2–M3b | Как в 0.7.0.26: HTC READY, HTT ep1 / WMI ep2, SERVICE_*, WMI INIT, WMI READY (MAC `XX:XX:XX:XX:XX:XX`, `Status=0`), DBS, HTT version 3.157 (16:07:50.271801) |
| `WmiUnknownRaw` | 5 событий: 0x16005 (16 байт), 0xB00B (12), 0x3A003 ×2 (456; первые 64 байта, тег 0x3AA), 0x1D021 (80). Байты — в XML |
| `M4aRing` | Все 4 кольца ниже 4 ГБ, `Overlap=0`, слот head/tail сразу за кольцом: refill 0x97C94000 (4096×8 Б), mac_buf0 0x97C8F000 и mac_buf1 0x97C8A000 (2048×8 Б), err_dst 0x97C81000 (1024×32 Б) |
| `HttH2tRaw` ×6 | 16:07:50.271967–.337021: SRING_SETUP refill / mac_buf0 / mac_buf1 / err_dst (по 52 байта), RX_RING_SELECTION_CFG mac 0 / mac 1 (по 68 байт). Слова info0/info1/intr_info/info2 и фильтра совпадают с эталонами `tests/m4a.c`, адреса — фактические |
| `HttT2hRaw` | 1 кадр, 20 байт, 16:07:50.271953 — **до** первого H2T: `30000000 11000B02 45034705 CD030306 00000000`. Тип 0x30; в qwz под этим номером `HTT_T2H_MSG_TYPE_PRIMARY_LINK_PEER_MIGRATE_IND` (qwzreg.h:13304). Не разбирался |
| `M4aTxCompletion` | Pipe 4: `Posted=7`, `TailWriteback=0x1C`, 4 слова → хвост 7 = posted, `AllComplete=1` (HTT version + 6 H2T) |
| `M4aStop` | `HttSent=6`, ожидание 2000 мс (16:07:52.339) |
| Итог | `M2OpenResult.Status=0x0`, `QmiResult=1`, `WlfwStage=13` |
| Первая ошибка | Нет |

Критерии M4a из плана выполнены: TX-completion на все 6 сообщений, нет SYS_ERR/RDDM, неожиданный T2H записан сырым.

DMA удержан: `PowerOffRequired=1`, `DpRetained=1`, `WmiMemoryRetained=1`, `M4aRingsRetained=1`, маркер M2 восстановлен. PnP код 10 ожидаем. Привязан `oem50.inf` (0.7.0.27); oem47, oem48, oem49 остаются в хранилище, в `$Protected` oem50 не добавлен. Перед любым следующим запуском нужно полное обесточивание. [Трасса ETW](wdi-0.7.0.27-m3b-manual.etl) · [XML](wdi-0.7.0.27-m3b-manual.xml) · [Сводка этапов](wdi-0.7.0.27-m3b-manual-stages.txt) · [Потери](wdi-0.7.0.27-m3b-manual-summary.txt) · [Консоль](wdi-0.7.0.27-m3b-manual-console.log)
