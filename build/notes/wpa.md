# M6: WPA2-PSK, 4-way, ключи

План и решения — [m6-plan.md](../archive/m6-plan.md). Раскладка INSTALL_KEY — [таблица](../archive/ref-layout-m6-step0.md) (`ref-layout.ps1 -Set m6`).

- `src/wpa.c` — чистые функции, `src/wpa_cng.c` — CNG (HMAC-SHA1, AES, случайные числа), PASSIVE_LEVEL. Тест `tests/m6.c` (имя не `wpa.c`: иначе сталкиваются obj).
- Пользование: `WcnWpaStart(PMK, BSSID, MAC, RSNE маяка)` → `WcnWpaInput` на каждый EAPOL → отправить `reply`, дождаться завершения, поставить ключи по `install_*`, вызвать `WcnWpaInstalled` → следующий кадр.
- В ETW можно только `WcnWpaResult`. `WcnWpa`, `reply` и сам кадр — нельзя.
- EAPOL на TX особой обработки не требует ни в qwz, ни в ath12k (native wifi, без QoS, без PROTECTED).
- ENCRYPT_TYPE банка: qwz не пишет; ath12k — только RAW при выключенном аппаратном шифровании.
- Тестам с `windows.h`/`bcrypt.h` нужен ISO и для заголовков (`um`, `shared`), буква диска меняется (G:/H:).
- `src/rsn.c` (в драйвере с 0.7.0.44) — проверка RSNE маяка, наш RSNE, разбор EAPOL-Key без секретов. Тест `tests/m6rsn.c`.
- PEER_ASSOC в RSN (qwz.c:17700, 24503): NEED_PTK_4_WAY вместо AUTH в обеих командах, is_assoc = 1 и до, и после ASSOC_RESP. AUTHORIZE — после установки ключей.
- В дескрипторе приёма со смещения 272 лежит копия начала кадра (128 байт): в трассу писать только первые 272 байта.
- Константы проверены скриптом ([таблица](../archive/ref-layout-m6-0.7.0.44.md)): ENCRYPT_TYPE банка 0x78, WEP_40 = 0, CCMP = 6, OPEN = 7; банк сейчас 0x4A02, с CCMP 0x4A32. Decrypt status: 0 OK, 1 UNPROTECTED, 2 DATA_ERR, 3 KEY_INVALID, 4 PEER_ENTRY_INVALID, 5 OTHER.
- На железе (0.7.0.44): EAPOL принимается до AUTHORIZE, TID 6, decrypt status 1; точка шлёт M1 четыре раза раз в секунду, потом deauth 15.
- С 0.7.0.45 `wpa.c` в драйвере. Исходы 4-way — `src/m6_step.c` (тест `tests/m6st.c`). Ключ: `wpa-key.ps1`, прогон с `-Wpa`.
- На железе (0.7.0.45): EAPOL уходит через TCL до AUTHORIZE, завершение source 3 status 0; весь 4-way 32 мс. Key RSC пришёл нулевым, порядок байтов не проверен.
- С 0.7.0.46 ключи в карте (на железе ответы status 0, 1–2 мс): `src/wmi_m6.c` (INSTALL_KEY), очередь PTK → GTK → AUTHORIZE в `src/m6_step.c`, приём `WcnRxToEthernetRsn`; тесты `m6key`, `m6st`. Все места ETW — [m6-step3-etw.md](../archive/m6-step3-etw.md).
- Групповой кадр: qwz ждёт заголовок CCMP перед LLC (qwz.c:15524), ath12k считает его снятым (dp_rx.c:988). На железе (0.7.0.46): снят, LLC сразу за заголовком 802.11, MIC тоже снят, бит PROTECTED остаётся. Unicast не проверен.
