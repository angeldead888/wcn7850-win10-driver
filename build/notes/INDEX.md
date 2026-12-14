# Справка: что где лежит (читать только нужный файл)

Обновлено 12.12.2026, после закрытия M6. Отчёты и планы до 0.7.0.48 — [архив](../archive/INDEX.md).

## Загрузка и транспорт
- [boot-qmi.md](boot-qmi.md) — порядок запуска, QMI/WLFW, M2, SERVICE_READY, mem_reqs
- [mhi.md](mhi.md) — окно MMIO, MSI, wake, MHI event rings, правила DMA
- [ce-htc.md](ce-htc.md) — CE-кольца, HTC, ожидание кредитов WMI

## Данные
- [dp-htt.md](dp-htt.md) — RXDMA/refill, SRING_SETUP, T2H 0x30, CMEM, REO/TCL до INIT
- [dp-rx.md](dp-rx.md) — приём данных: REO, hal_rx_desc_wcn7850, защищённые кадры, decrypt status, PN
- [dp-tx.md](dp-tx.md) — передача: TCL, банк, завершение WBM, пополнение refill
- [reo-cmd.md](reo-cmd.md) — кольцо команд REO (REO_CMD + REO_STATUS): команды, статусы, прогоны REO-1..3; M7-2 GET_QUEUE_STATS, M7-4 PN в REO TID 0..15 и кольца ошибок (расхождение DA_MCBC qwz/ath12k); M7-5 приём ADDBA/DELBA (qwz, net80211, решения ревьюера)
- [ndis.md](ndis.md) — miniport 802.3: Initialize, Halt, перевод кадров

## WMI
- [wmi-pdev-vdev.md](wmi-pdev-vdev.md) — pdev-параметры, каналы world, caps, VDEV_CREATE
- [wmi-scan.md](wmi-scan.md) — START_SCAN, SCAN_EVENT, MGMT_RX
- [wmi-mgmt.md](wmi-mgmt.md) — BSS, режим и скорость, VDEV_START, AUTH/ASSOC, PEER_ASSOC, VDEV_UP, отключение M7-3 (deauth, PEER_DELETE, VDEV_STOP)
- [wmi-peer.md](wmi-peer.md) — PEER_CREATE, PEER_MAP, DEFAULT_ROUTING, REO-очереди
- [wmi-key.md](wmi-key.md) — INSTALL_KEY: команда, порядок, RSC; смена GTK (`m6_rekey.c`, пройдена на 0.7.0.50); банк TX
- [oem-ids.md](oem-ids.md) — теги и id WMI, события OEM без имени

## Безопасность
- [wpa.md](wpa.md) — WPA2-PSK: 4-way, что нельзя в ETW

## Сверка и разборы
- [peers-review.md](peers-review.md) — как WCN7850 водят другие драйверы (qwz, ath12k, FreeBSD, macOS), выводы 1–20;
  сверка нашего кода с 19–20 — [peers-check-19-20.md](../archive/peers-check-19-20.md) (11 совпадает, 3 расходится)
- [ping-116-4.md](../archive/ping-116-4.md) — ping 116 / 4–16 мс через раз: гипотеза ADDBA (открыт; с точкой Ubuntu — 15 мс)
- [layouts.md](layouts.md) — расхождения раскладок qwz/ath12k, hal_rx_desc, где таблицы смещений
- [qwz-port-analysis.md](../archive/qwz-port-analysis.md) — перенос qwz на Windows; [m1-windows-architecture-d5b.md](../archive/m1-windows-architecture-d5b.md) — архитектура и D5b

## Планы
- [m7-plan.md](../archive/m7-plan.md) — M7 по пунктам: REO, ADDBA, D5b, отключение, выключение, долгий прогон
- [m7-d5b-plan.md](../archive/m7-d5b-plan.md) — сброс SoC без обесточивания: последовательность qwz, прогоны R0–R6, дополнения peers-review

## Окружение
- [sources.md](sources.md) — эталоны и лицензии
- [build.md](build.md) — eWDK, ISO (H:), тесты, подпись
- Точка Ubuntu и ap-check — HANDOFF, раздел «Окружение»; проверки 12.12 — [ap-check-0.7.0.50.md](../archive/ap-check-0.7.0.50.md)
