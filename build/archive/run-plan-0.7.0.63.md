# План WARM-4 на 0.7.0.63 (ждёт ревью пакета и подтверждения владельца)

0. Условие запуска: ревьюер принял package-0.7.0.63.txt (включая вопрос о двух записях wake doorbell при 0).
1. Владелец обесточивает ПК → холодная загрузка → «загружен».
2. Только чтение: маркер, testsigning, hiberboot 0, «Ethernet 4» не в ICS, ap-check -Mode Check (MATCHES, к. 44).
3. С согласия владельца (13.12, «да, согласен»): HKLM\...\Services\wcn7850\Parameters, StopOnShutdown = 0 (REG_DWORD).
4. run-m3b.ps1 -Version 0.7.0.63 -Stage warm4-ctl -WaitSeconds 380 -Wpa -PingTarget gateway -PingCount 300
   (установка нового пакета, новый oemNN; маркер снимает скрипт в этом прогоне).
5. В трассе этапа: M7StopParam StopOnShutdown=0 Found=1; конец окна M7Disconnect → M7Park. Снимок «до».
6. «Перезагружайте» (~70 с после конца окна) → владелец: Пуск → Перезагрузка.
7. После, только чтение: карта и порт bus 4 dev 5, код, WHEA/BugCheck; PMK нет, WpaKey удалён, маркер на месте.
8. Удалить значение StopOnShutdown; отчёт build\warm-4.md (10 строк); владелец обесточивает.
Итог: карта пропала → M7-10 засчитан; карта на месте → вопрос ревьюеру.
