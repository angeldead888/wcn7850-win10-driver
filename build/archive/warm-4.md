# WARM-4 (контроль), 0.7.0.63 / oem88, StopOnShutdown = 0 — 13.12.2026: **карта пропала**
1. Холодная загрузка 20:15:30; предусловия: маркер, ключ сети, «Ethernet 4» не в ICS, точка MATCHES к. 44 HT40+ (по ключу SSH, [ap-check](ap-check-0.7.0.63.txt)).
2. StopOnShutdown = 0 (REG_DWORD) поставлен до прогона; в трассе M7StopParam StopOnShutdown=0 Found=1 Type=4 Status 0.
3. Прогон warm4-ctl ([итог](wdi-0.7.0.63-warm4-ctl-manual-summary.txt)): пакет oem88; окно — M7StopSummary Done (deauth reason 3), M7StopArmed, M7Park 20:24:52.126.
4. После скрипта: PMK в трассе нет, WpaKey удалён, маркер на месте; снимок «до» 20:26:00 ([warm-4-pre](warm-4-pre.txt)): порт и карта на месте.
5. Перезагрузка владельцем: 1074 20:26:06.8 (~75 с после конца окна), 6006 20:26:08.6, Kernel-General 13 20:26:12.2; загрузка 20:26:33.
6. После ([warm-4-post](warm-4-post.txt)): порт bus 4 dev 5 и карта bus 5 — Present False (CM_PROB_PHANTOM); WHEA 0, BugCheck 0, Kernel-Power 41 нет.
7. Ключа M7Stop нет (ожидаемо при 0: ShutdownEx только флаги).
8. Значение StopOnShutdown удалено после проверки.
9. Итог по заданию: без R1–R4 при выключении тёплая перезагрузка теряет карту (как WARM-1), с ними (0.7.0.62, WARM-3) — карта на месте → M7-10 засчитан.
10. Замечание: tools/ap-check.ps1 -Mode Check ждёт пароль (PubkeyAuthentication=no) — остановлен, проверка сделана тем же ap-check.sh по ключу. Далее — обесточивание владельцем.
