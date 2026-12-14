# WCN7850 / NCM865 — экспериментальный драйвер Wi-Fi для Windows 10 x64

*Experimental, diagnostic NDIS miniport for the Qualcomm WCN7850 (FastConnect 7800, module NCM865) on Windows 10 x64.
Research code: WPA2-Personal station works on one test machine. Not a product. Documentation is in Russian.*

Диагностический минипорт NDIS 6.50 (802.3 наружу) для PCI `17CB:1107`, подсистема `105B:E0F7` (модуль NCM865),
Windows 10 21H2 x64 (19044). Написан с нуля под KMDF/NDIS; основной эталон — драйвер OpenBSD qwz(4).
Цель — обычная станция WPA2-Personal на Windows 10, где штатного драйвера для этой карты нет.

## Статус (0.7.0.67, 14.12.2026)

| Этап | Результат на железе | Отчёт |
|---|---|---|
| M1 | Загрузка прошивки по MHI, связь с ней по QRTR/QMI | [mhi-0.7.0.16-m1](build/archive/mhi-0.7.0.16-m1.md) |
| M2 | WLFW готова (OEM-прошивка) | [mhi-0.7.0.22-m2-oem](build/archive/mhi-0.7.0.22-m2-oem.md) |
| M3 | CE, HTC, WMI READY, MAC | [mhi-0.7.0.26-m3b](build/archive/mhi-0.7.0.26-m3b.md) |
| M4 | Сканирование 24 каналов | [mhi-0.7.0.33-m4d](build/archive/mhi-0.7.0.33-m4d.md) |
| M5 | Открытая сеть: DHCP, ping 20/20 | [mhi-0.7.0.43-m5c3-3](build/archive/mhi-0.7.0.43-m5c3-3.md) |
| M6 | WPA2-PSK (CCMP), смена GTK | [mhi-0.7.0.50-m6-5b2](build/archive/mhi-0.7.0.50-m6-5b2.md) |
| M7 | REO/BA, PN, отключение, восстановление R1–R4, 2100 с под нагрузкой | [mhi-0.7.0.66-m7-11b](build/mhi-0.7.0.66-m7-11b.md) |
| M8-1 | TX без потерь: ping 900/900, GTK 35/35 | [mhi-0.7.0.67-m8-1](build/mhi-0.7.0.67-m8-1.md) |

Подробное состояние и открытые вопросы — [HANDOFF.md](HANDOFF.md). Справка по подсистемам — [build/notes/INDEX.md](build/notes/INDEX.md),
архив отчётов по вехам — [build/archive/INDEX.md](build/archive/INDEX.md).

Чего нет: WDI (Windows видит карту как Ethernet, а не как Wi-Fi-адаптер), выбор сети из интерфейса Windows
(SSID задаётся в INF, пароль — через `wpa-key.ps1`), WPA3, роуминг, энергосбережение, Wi-Fi 6/7-возможности, Bluetooth,
Windows 11.

## ⚠️ Предупреждения

- **Это исследовательский код уровня ядра.** Ошибка в драйвере — это BSOD, зависание или порча памяти. Используйте только на
  машине, которую не жалко, с резервной копией и доступом к восстановлению. Прочитайте [ROLLBACK.md](ROLLBACK.md) до установки.
- Драйвер не подписан для производства: нужен режим тестовой подписи (`bcdedit /set testsigning on`), который требует
  отключить Secure Boot и приостановить BitLocker. Это снижает защищённость системы.
- Драйвер выделяет DMA-память ниже 4 ГБ и удерживает её до выключения питания; после выгрузки драйвера ПК нужно
  **обесточить** перед следующим запуском (карта продолжает DMA). Повторный старт без холодной загрузки не поддерживается.
- Проверен на одном экземпляре железа (`PCI\VEN_17CB&DEV_1107&SUBSYS_E0F7105B&REV_01`). Другие подсистемы и ревизии
  WCN7850 не проверялись; INF привязан только к этому ID.
- Прошивка в репозитории **не распространяется** (см. ниже).
- Нет никаких гарантий — см. [LICENSE](LICENSE).

## Структура

| Путь | Что |
|---|---|
| `src/` | драйвер: `wdi_miniport.c` — вход и этапы; `mhi_*`, `boot_*` — загрузка; `qrtr_m1`, `wlfw_m2` — QMI; `ce_*`, `wmi_*`, `htt_*` — команды; `rx_*`, `tx_*`, `reo_*` — данные; `wpa*`, `rsn`, `m6_*` — WPA2 |
| `tests/` | модельные тесты на каждый этап (C, без железа), `frames/` — кадры из ETW, `mock/` — заглушки WDK |
| `tools/` | генераторы и сверка констант, разбор ETW, проверка тестовой точки |
| `wcn7850.inf`, `wcn7850.vcxproj` | пакет и проект WDK |
| `ewdk-build.cmd`, `build-core.cmd` | сборка в eWDK |
| `run-m3b.ps1`, `wpa-key.ps1`, `clear-m2-marker.ps1`, `identify.ps1` | прогон, пароль Wi-Fi (DPAPI), маркер холодного старта, опознание карты |
| `build/notes/` | справка по темам |
| `build/*.md`, `build/archive/*.md`, `build/review-codex/` | планы и отчёты по вехам, ревью |
| `CLAUDE.md`, `HANDOFF.md`, `START-HERE.md`, `README-dev.md` | правила разработки, состояние, исходное задание, рабочий README |

Пути в скриптах и отчётах обезличены: `<root>` — каталог, где лежала рабочая копия (в ней проект находился в
`<root>\NCM865-Win10-Codex-Handoff\WCN7850`). Перед запуском скриптов подставьте свои пути. MAC-адреса и адреса сети
заменены (`XX:XX:XX:XX:XX:XX`, `192.0.2.x`; в тестах — `02:00:00:00:00:0N`).

## Сборка

Нужны [Enterprise WDK](https://learn.microsoft.com/windows-hardware/drivers/download-the-wdk) для Windows 10 2004
(eWDK 19041, VS 2019 Build Tools) и тестовый сертификат подписи кода.

1. Распаковать или смонтировать eWDK; в `ewdk-build.cmd` указать путь к нему и к каталогу проекта.
2. Сборка драйвера (`/W4 /WX`): `cmd /c ewdk-build.cmd` → `x64\Debug\wcn7850.sys`.
3. Модельные тесты: `build\m3b-test-0.7.0.67\run.cmd` (MSVC из eWDK; для линковки нужен `um\x64` из ISO eWDK,
   буква диска — переменная `WCN_ISO`), ожидается `ALL PASS`. `tests/run.sh` (gcc/clang) покрывает только ранние
   этапы (до M4b) и не поддерживается.
4. Положить файлы прошивки рядом с `wcn7850.sys`, `InfVerif`, подписать SYS, `Inf2Cat`, подписать CAT своим тестовым
   сертификатом (`signtool sign /fd sha256 ...`).
5. Установка: `pnputil /add-driver wcn7850.inf /install` на машине в режиме тестовой подписи. Порядок прогона и
   диагностики — [README-dev.md](README-dev.md) и `run-m3b.ps1`.

Подробности — [build/notes/build.md](build/notes/build.md). Готовые `.sys`/`.cat` в репозиторий не входят.

## Прошивка

Файлы прошивки Qualcomm и board data (BDF) принадлежат их владельцам и здесь не распространяются. Драйвер читает их из
каталога, где лежит загруженный `wcn7850.sys` (`DriverDirectoryImage`), поэтому их нужно положить в пакет рядом с SYS
до `Inf2Cat`:

| Файл | Откуда |
|---|---|
| `wlanfw20.mbn` | OEM-пакет драйвера Qualcomm WLAN 3.1.0.1794 для модуля NCM865 (ветка `New/Wlan`), SHA-256 `27634b3cd3d676cf28171b2c22b1eccdc3d6c86f9d4e78a2aacf77ebf25aa1e3` |
| `bdwlan_wcn785x_2p0_ncm865.elf` | тот же пакет, SHA-256 `44846045988e12fbac491a8de6f17db30d8f9ca464619f9d8c919b52d0e70978` |
| `regdb.bin`, `phy_ucode20.elf` | тот же пакет |

Пакет поставляется производителем ноутбука/модуля вместе с драйвером для Windows 11. Используйте только файлы, которые вы
получили законно и условия которых это позволяют. Прошивка из `linux-firmware` (`ath12k/WCN7850/hw2.0`) имеет другой
формат board data и с этой сборкой не проверялась.

## Благодарности

- **Stefan Sperling** и разработчики OpenBSD — драйвер [qwz(4)](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c),
  основной эталон этого проекта.
- **Damien Bergamini** и разработчики OpenBSD net80211 — логика 4-way handshake и CCMP.
- Разработчики Linux **ath12k** и **MHI** (Qualcomm Innovation Center, The Linux Foundation) — сверка протокола.
- Точные ревизии всех эталонов — [build/notes/sources.md](build/notes/sources.md).

## Лицензия

[ISC](LICENSE), с уведомлениями авторов OpenBSD qwz(4) и net80211 для производных частей. Прошивка в лицензию не входит.
