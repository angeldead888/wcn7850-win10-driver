# M7-9, D5b R4 на 0.7.0.61 / oem86 — **пройден** (13.12.2026, 17:04–17:12, -Stage m7-9)

Трассы: `wdi-0.7.0.61-m7-9-manual-*`; вывод — `run-0.7.0.61-out.txt`; точка — `ap-0.7.0.61.log`. План — run-plan-0.7.0.61.md.

## R4 (17:11:55.399–.599, 200 мс)
- BHIe база 0x224; 4 вектора записаны 0, прочитаны 0. Окно 0x310C: прочитано 0x4000003F.
- Q6 cookie 0x0. **WARM_SW_ENTRY: до 0x014B6E65, после записи 0 — снова 0x014B6E65** (запись не удержалась; записано, не стоп).
- 0x3008: первое 0x4, после set 0x5 (flush), после clear 0x4, через 10 мс 0x4. FFFFFFFF нет.
- После импульса MHISTATUS 0xFF04 (SYSERR, как в D5) → MHI RESET: бит снят за 23 мс (2 опроса), MHISTATUS 0, INTVEC = 0.
- **PBL с первого опроса (0 мс): MHICTRL 0, MHISTATUS 0, EE 0 = эталон gate** (BootRegisters gate: MhiCtrl 0, MhiStatus 0, EE 0). RefSame 1.
- Записей R4: 10 (CeWrite 9 всего с R3, CeWindow 1, Boot 2). Затвор: BlockedAfterM3 0, Allowed 12 (R2 вне счёта), Sealed 1.

## После
- 5 с: MHICTRL 0, MHISTATUS 0, EE 0, INTVEC 0, BHI status 0 (было 0x87EBA543 до R3).
- Тишина AfterR4 10 с: 101 выборка, RegionsChanged 0, CtrlNew 0, CtrlSysErr 0, SysErrFree5s 1.

## Прежнее без изменений
- R1: QMI OFF ответ за 26 мс, STOP 20/21 код 1. R2: M3 за 16 мс. R3: RESET снят за 17 мс, MHISTATUS 0x101; INTVEC в M3 = FFFFFFFF (записано).
- ping 300/300, 2–29 мс, среднее 15; TX отброшено 0. Deauth при завершении есть в ap.log.
- PMK в трассе нет, `WpaKey` удалён, маркер на месте. Карта после прогона: OK, код 0 (oem86).

Следующий шаг по заданию: WARM-2 (warm-2.md), затем обесточивание.
