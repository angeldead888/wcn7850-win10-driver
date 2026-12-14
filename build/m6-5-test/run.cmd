@echo off
call "<root>\ewdk-build-tools.tmp\BuildEnv\SetupBuildEnv.cmd" amd64 >nul
@echo off
if not defined WCN_ISO set "WCN_ISO=G:"
set "INCLUDE=%INCLUDE%;%WDKContentRoot%\Include\10.0.19041.0\ucrt;%WCN_ISO%\Program Files\Windows Kits\10\Include\10.0.19041.0\um;%WCN_ISO%\Program Files\Windows Kits\10\Include\10.0.19041.0\shared"
set "LIB=%LIB%;%WDKContentRoot%\Lib\10.0.19041.0\ucrt\x64;%WCN_ISO%\Program Files\Windows Kits\10\Lib\10.0.19041.0\um\x64"
cd /d "<root>\NCM865-Win10-Codex-Handoff\WCN7850"
set "W=C:\Temp\claude\s\474812831496\scratchpad\t5"
if exist "%W%" rmdir /s /q "%W%"
mkdir "%W%"
set "F=/nologo /W4 /WX /wd4221 /TC /D_CRT_SECURE_NO_WARNINGS"
call :t m6g    "tests\m6g.c src\rx_pn.c src\m6_rekey.c src\wpa.c src\wpa_cng.c src\rsn.c src\tx_m5c3.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
echo M6 STEP 5 MODEL TESTS PASS
exit /b 0
:t
echo === %1 ===
mkdir "%W%\%1"
cl %F% /Fo"%W%\%1\\" /Fe"%W%\%1.exe" %~2 || (echo BUILD FAIL %1 & exit /b 1)
"%W%\%1.exe" || (echo RUN FAIL %1 & exit /b 1)
exit /b 0






