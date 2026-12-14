# WARM-4, шаг 0: код 0.7.0.53 (build\archive\src-0.7.0.53) — 13.12.2026

## В карту не пишут
- Конец окна (wdi_miniport.c:4049–4072): M7Disconnect → TxClose, SetLink(FALSE), M5cDiag, M7R0 (только чтение регистров), трасса → return; поток завершается. В done: (4872–4906) только освобождение неопубликованной памяти, трасса, quiescing=1.
- ShutdownEx (5231–5237): только флаги stopping=1, msi_enabled=0.
- Halt (5192–5201): StopAndWait (поток уже завершён) → ReleaseBootResources (NdisMDeregisterInterruptEx; DisableMessage меняет только маску в памяти; BAR не снимается при bar_retained) → ReleaseAdapter. Записей MMIO нет.
- Вывод: ShutdownEx и Halt в карту не пишут, чип остаётся в AMSS/M0 после M7Disconnect.

## Отличие от 0.7.0.62 (состояние чипа перед перезагрузкой)
1. Park: в 0.53 поток после окна завершается; в 0.62 он стоит в M7Park (4051) и ждёт запрос на остановку, проверяя раз в секунду.
2. Force wake: в обеих версиях 0x3004=1 ставится при настройке CE (0.53:813, 0.62:882) и не снимается — одинаково.
3. Quiescing: в обеих =1 (0.53 — в done:, 0.62 — в M7Park); в 0.62 только при вызове ShutdownEx/Halt пошли бы R1–R4 (WcnStopChip).

## Предусловия прогона (только чтение) — не выполнены
- Карта привязана к oem87.inf 0.7.0.62; -SkipInstall не меняет привязку → run-m3b.ps1:163 остановится («ожидалась 0.7.0.53»).
- oem79 есть в хранилище (0.7.0.53), но входит в $Protected → run-m3b.ps1:165 остановится.
- Пакет лежит в build\archive\diagnostic-package-0.7.0.53, скрипт ищет его в build\ → run-m3b.ps1:134 остановится.
