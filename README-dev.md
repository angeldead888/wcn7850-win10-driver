# WCN7850 / NCM865 для Windows 10 x64

Диагностический минипорт NDIS (802.3) для PCI 17CB:1107, подсистема 105B:E0F7, Windows 10 21H2 x64. Прошивка — OEM из пакета Qualcomm 3.1.0.1794.
Состояние и база — [HANDOFF.md](HANDOFF.md), правила — [CLAUDE.md](CLAUDE.md), откат — [ROLLBACK.md](ROLLBACK.md). Прежний README — [build/archive/README-history.md](build/archive/README-history.md).

## Папки
| Путь | Что |
|---|---|
| `src/` | исходники драйвера (`wdi_miniport.c` — вход и этапы, `wmi_*`, `m6_*`, `rx_*`, `tx_*`, `reo_*`) |
| `tests/` | модельные тесты (по одному на этап), `frames/` — реальные кадры из ETW, `mock/` |
| `tools/` | генераторы констант (`wcn-constants`, `reo-constants`), `m4-symbols`, `ref-layout`, `dump-etw-frame`, `ap-check` (точка) |
| `wcn7850.inf`, `wcn7850.vcxproj` | пакет и проект WDK |
| `run-m3b.ps1`, `wpa-key.ps1`, `clear-m2-marker.ps1`, `identify.ps1` | прогон, пароль Wi-Fi (только владелец), маркер M2, опознание карты |
| `build/` | текущие 0.7.0.63–0.7.0.64 (пакет, тесты, исходники, трассы, отчёты), действующие планы, `ap/`, эталоны |
| `build/notes/` | справка по темам — [INDEX](build/notes/INDEX.md) |
| `build/*-reference/`, `build/net80211-m6/` | эталоны: OpenBSD qwz (основной), ath12k, MHI, net80211 |
| `build/rollback-before-first-install/` | состояние ПК до первой установки (BCD, BitLocker, сертификат) |
| `build/archive/` | всё до 0.7.0.62 (0.7.0.57 не испытан) — [INDEX](build/archive/INDEX.md) |

## Сборка (п.6 CLAUDE.md)
1. Новый номер в `wcn7850.inf` (DriverVer).
2. Драйвер: `cmd /c <root>\ewdk-build.tmp.cmd` (eWDK 19041, /W4 /WX) → журнал в `build/wdk-<в>.txt`.
3. Модельные тесты: смонтировать `<root>\EWDK-19041.iso` только для чтения (сейчас H:), копия `build/m3b-test-<в>/run.cmd`
   с новыми путями → `tests-output.txt`, ALL PASS; ISO отмонтировать.
4. InfVerif, подпись SYS → Inf2Cat → CAT тестовым сертификатом, проверка подписей → `build/sign-<в>.txt`.
5. `build/diagnostic-package-<в>`, хеши — `build/package-<в>.txt`, копия исходников — `build/src-<в>`. Обновить HANDOFF.
Подробности (LIB, сертификат, флаги) — [build/notes/build.md](build/notes/build.md).

## Прогон (только после подтверждения владельца)
1. План до 10 строк → подтверждение. Владелец обесточивает ПК (DMA удержан с прошлого прогона).
2. Для WPA2: точка поднята, `tools/ap-check.ps1 -Mode Check` до gate; пароль — владелец через `wpa-key.ps1`.
3. PowerShell администратора: `.\run-m3b.ps1 -Version <в> [-Stage <имя>] [-PingCount N]`;
   пакет уже в хранилище — `-SkipInstall -PublishedInf oemNN.inf`. Ручной порядок — [build/RUN-MANUAL.md](build/archive/RUN-MANUAL.md).
4. Итоги — `build/wdi-<в>-<этап>-summary.txt` и `-net.txt`; после — `ap-check -Mode Tail`; отчёт `build/mhi-<в>-<этап>.md`.
