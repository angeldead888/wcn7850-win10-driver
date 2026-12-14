# План M7-10b (0.7.0.62 / oem87, -SkipInstall): трасса выключения через AutoLogger, 13.12.2026

1. С согласия владельца (системный реестр) — `HKLM\SYSTEM\CurrentControlSet\Control\WMI\Autologger\WcnShutdown`: Start=1, Guid={4879F437-4D16-42D1-902A-262B80948211} (новый), FileName=<root>\NCM865-Win10-Codex-Handoff\WCN7850\build\shutdown-m7-10b.etl, BufferSize=64 (КБ), MinimumBuffers=64 (2 на ЦП, ЦП 32), MaximumBuffers=84 (+20), FlushTimer=1 (с, минимум), MaxFileSize=0 (без предела: иначе 100 МБ и конец обрезан), LogFileMode/ClockType — по умолчанию (последовательный файл, QPC). Подраздел {4ABDEF0D-976F-4D38-B94E-2107E79413AC} (WCN7850.WDI, как $Provider run-m3b): Enabled=1, EnableLevel=0xFF, MatchAnyKeyword=0xFFFFFFFFFFFFFFFF (QWORD).
2. Владелец обесточивает ПК → холодная загрузка. Только чтение: `logman query -ets` (WcnShutdown есть), Status=0, файл создан; маркер, код 10 (0.7.0.62 / oem87), ICS/маршрут, wpa-key -Check, ap-check Check. Если D: при загрузке недоступен (Status ≠ 0, сессии нет) — стоп, вопрос (вариант: FileName по умолчанию в %SystemRoot%\System32\LogFiles\WMI).
3. `run-m3b.ps1 -Version 0.7.0.62 -SkipInstall -PublishedInf oem87.inf -Stage m7-10b -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300` (согласие владельца на -SkipInstall). oem87 не в $Protected — иначе run-m3b откажет.
4. После скрипта: PMK/WpaKey/маркер; Start=0 у WcnShutdown (сессия идёт до выключения; файл при следующей загрузке не перезапишется); снимок «до». Сразу «перезагружайте» → Пуск → Перезагрузка.
5. После загрузки, только чтение: `wpa-key -Find` по etl (PMK); etl → xml (tracerpt), Select-String ≤ 30: M7StopAsk, M7StopChip, M7R1..R4, M7R2Gate StopEnd; карта/порт/код, WHEA/BugCheck, ключ M7Stop.
6. Затем удалить ключ Autologger\WcnShutdown (сессия той загрузки уже не идёт); проверить `logman query -ets`.
7. Успех: M7StopAsk Source=Shutdown, M7StopChip Done, Step Pbl, EE 0 после R4, BlockedAfterM3 0; карта на месте.
8. M7StopAsk есть, M7Stop в реестре нет → реестр закрыт к ShutdownEx: запись итога в реестр убрать (вывод в notes) — отдельной сборкой.
9. M7StopAsk нет вовсе → стоп, вопрос ревьюеру. Карта пропала → стоп, обесточивание, отчёт.
10. Отчёт build\mhi-0.7.0.62-m7-10b.md (10 строк). После — обесточивание владельцем. Один запуск на цикл питания.
