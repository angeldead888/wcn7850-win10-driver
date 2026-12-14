# Сборка, модельные тесты, подпись

Особенности сборки: в распакованном eWDK нет `um\x64` (kernel32.lib), для линковки модельных тестов смонтировать `<root>\EWDK-19041.iso` только для чтения (букву даёт Mount-DiskImage, 12.12 и 13.12 — G:; в `run.cmd` обоих наборов — `WCN_ISO`, по умолчанию G:; при другой букве задать `WCN_ISO`) и добавить `<диск>:\Program Files\Windows Kits\10\Lib\10.0.19041.0\um\x64` в LIB, после — отмонтировать. Модельные тесты MSVC собираются с `/W4 /WX /wd4221` (C99-инициализация в `check.c`, `mhi_ring.c`). Подпись: `signtool sign /fd sha256 /s My /sha1 02AB070890BFDACBC8931D84E6B4680BB8418A16` из CurrentUser, прав администратора не требует, без метки времени; порядок — SYS, Inf2Cat, CAT.

- Сборка: `<root>\ewdk-build.tmp.cmd`. Модельные тесты: `build\m3b-test-0.7.0.62\run.cmd` (пути прописаны, буква ISO — `WCN_ISO`, по умолчанию G:; временные файлы — `<аргумент 1 или %TEMP%>\wcn-model-tests`, стирается только эта папка); тесты шага 5 M6 — `build\m6-5-test`. Имена событий — `tools\m4-symbols.ps1`. `tools\wcn-constants.ps1` — отдельным процессом (`powershell -File`): после m4-symbols в том же процессе падает на WMI_TAG_SERVICE_READY_EXT2_EVENT (13.12).
- Порядок п.6: WDK → тесты → InfVerif → SYS, Inf2Cat, CAT → проверка подписей → `build\package-<версия>.txt`.

## 0.7.0.65
Запуск модельных тестов в build/archive/m3b-test-0.7.0.65/run.cmd и m6.cmd (WCN_ISO). Для проверки на исходниках 64 — baseline.cmd, старые src и новые tests в baseline/, [результаты](../archive/h2-tests-on-0.7.0.64.txt). Пять RUN FAIL ожидаемы только на 64. tests/h2-ap.ps1 проверяет вызов SSH локальной подменой. Проверка патча — git apply --check -p2 из каталога снимка.

## 0.7.0.66
Сборка и проверки описаны в [пакете](../package-0.7.0.66.txt). Для ref-layout использовать среду MSVC из m3b-test-0.7.0.66/layout.cmd с подключённым ISO. Дополнительный локальный тест нагрузки — `powershell -NoProfile -ExecutionPolicy Bypass -File tests\m7-load.ps1 -Work build\m3b-test-0.7.0.66`. Требуется node.exe. Вместо сетевых процессов тест запускает локальный обработчик двоичных потоков. Подключение к точке и права администратора не нужны.
