# WARM-3 — тёплая перезагрузка после 0.7.0.62 (M7-10), 13.12.2026 — карта на месте; M7Stop не записан

1. До ([warm-3-pre.txt](warm-3-pre.txt), 19:15:45, загрузка 19:06:10): порт 1022:43F5 bus 4 dev 5 — OK; карта 17CB:1107 — OK, код 0, 0.7.0.62 / oem87; маркер на месте; M7Stop нет; WHEA 0, BugCheck 0.
2. Чип: в AMSS, поток в M7Park с 19:14:49 (после M7Disconnect), R1–R4 ждут ShutdownEx.
3. Пуск → Перезагрузка (владелец): 1074 в 19:15:57, 6006 в 19:16:00, Kernel-Power 109 в 19:16:05; загрузка 19:16:27.
4. После ([warm-3-post.txt](warm-3-post.txt), 19:17:10): порт bus 4 dev 5 — OK, код 0; карта на месте, bus 5 dev 0, **код 10** (маркер), 0.7.0.62 / oem87.
5. С загрузки: WHEA 0, BugCheck 0, Kernel-Power 41 нет, ошибок pci нет (только Kernel-PnP 219 для USB-устройства 2717:FF40 — не наше).
6. **Ключа `Services\wcn7850\M7Stop` нет**: Source/Result/Step/Writes/EeAfter не получены. Критерий по карте выполнен (как WARM-2), критерий по M7Stop — нет.
7. ap-check Tail: deauth reason 3 от карты в конце окна, AP-STA-DISCONNECTED. Дальше — обесточивание владельцем.
