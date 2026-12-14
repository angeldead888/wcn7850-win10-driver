# Задание A (GROUPUP): разбор PnOkGroup по трассам 0.7.0.54 и 0.7.0.55 — сдано 13.12, без прогона

1. Баланс кадров (M5cCount): 54 — 565 = 7 EAPOL + 324 unicast и 5 group в Windows + 229 эхо; 55 — 472 = 7 + 319 + 0 group + 146 эхо; все счётчики отброса 0 в обоих.
2. PnOkGroup по судьбе: 54 — 229 = эхо (SA = наш MAC) 224 + в Windows 5 + отброшено 0 + неучтено 0; 55 — 141 = эхо 141 + 0 + 0 + 0. Group-кадров 54 — 234 = PnOkGroup 229 + PnLearn 5, 55 — 146 = 141 + 5 (в 54 PnLearn 7 = 5 group + 2 unicast: в трассе только сумма, деление выведено из unicast 324 = PnOkUnicast 322 + 2).
3. 5 кадров 54 в Windows — счётчики Windows Multicast 2 + Broadcast 3; чужих group-кадров не отброшено, поэтому сырые 64 байта не требуются. GroupUp 0 в 55 — не потеря: чужих group-кадров не было (Multicast 0, Broadcast 0).
4. Ethertype и SA этих 5 кадров по трассе не установить: M5cRx пишет первые 50 кадров, заголовки только первых 5; среди 50 отданные — №13, 31, 35 (ARP), unicast или group — неизвестно.
5. Не хватает: события на каждый group-кадр, отданный Windows (DA, SA, ethertype); PnLearn и эха раздельно по unicast/group. Код не менялся.

Источник: трассы 0.7.0.54 и 0.7.0.55 (`build/archive/wdi-0.7.0.54.zip`, `wdi-0.7.0.55.zip`: M5cCount, PN-счётчики, net-post); подробнее — `build/archive/mhi-0.7.0.55-m7-5.md` (раздел GroupUp), `build/notes/dp-rx.md`.
