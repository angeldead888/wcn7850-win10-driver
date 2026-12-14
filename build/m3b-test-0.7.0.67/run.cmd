@echo off
rem Usage: run.cmd [temp-base]. ISO drive: WCN_ISO (default G:). Unique output subdirectory per invocation.
if not defined WCN_ISO set "WCN_ISO=G:"
if "%~1"=="" (set "WB=%TEMP%") else (set "WB=%~f1")
call "<root>\ewdk-build-tools.tmp\BuildEnv\SetupBuildEnv.cmd" amd64 >nul
@echo off
set "INCLUDE=%INCLUDE%;%WDKContentRoot%\Include\10.0.19041.0\ucrt;%WCN_ISO%\Program Files\Windows Kits\10\Include\10.0.19041.0\um;%WCN_ISO%\Program Files\Windows Kits\10\Include\10.0.19041.0\shared"
set "LIB=%LIB%;%WDKContentRoot%\Lib\10.0.19041.0\ucrt\x64;%WCN_ISO%\Program Files\Windows Kits\10\Lib\10.0.19041.0\um\x64"
cd /d "<root>\NCM865-Win10-Codex-Handoff\WCN7850"
set "W=%WB%\wcn-model-tests"
set "W=%W%-%RANDOM%-%RANDOM%"
mkdir "%W%"
set "F=/nologo /W4 /WX /wd4221 /TC /D_CRT_SECURE_NO_WARNINGS"
powershell -NoProfile -ExecutionPolicy Bypass -File tests\h2-extract.ps1 "%W%\callbacks.inc" || exit /b 1
set "INCLUDE=%W%;%INCLUDE%"
powershell -NoProfile -ExecutionPolicy Bypass -File tests\h2-ap.ps1 -Tool tools\ap-check.ps1 -Work "%W%" || exit /b 1
call :t batch "tests\h2_batch.c src\reo_cmd.c src\wmi_m5a2.c" || exit /b 1
call :t h2ndis "tests\h2_ndis.c src\tx_m5c3.c" || exit /b 1
call :t base   "src\wcn.c src\bss.c src\bhie.c tests\check.c" || exit /b 1
call :t dma    "/I tests\mock tests\dma_lifetime.c src\bhie.c src\boot_protocol.c src\boot_dma_windows.c src\boot_mmio_windows.c src\mhi_host.c src\mhi_host_windows.c" || exit /b 1
call :t session "/I tests\mock tests\boot_session.c src\boot_protocol.c src\boot_mmio_windows.c" || exit /b 1
call :t rings  "tests\mhi_ring.c src\mhi_host.c" || exit /b 1
call :t m1     "tests\m1.c src\mhi_host.c src\qrtr_m1.c" || exit /b 1
call :t m2     "tests\m2.c src\qrtr_m1.c src\wlfw_m2.c src\mhi_host.c src\ce_m3a.c" || exit /b 1
call :t m3a    "tests\m3a.c src\mhi_host.c src\ce_m3a.c src\wlfw_m2.c" || exit /b 1
call :t m3b    "tests\m3b.c src\mhi_host.c src\ce_m3a.c src\wlfw_m2.c src\wmi_m3b.c" || exit /b 1
call :t m4a    "tests\m4a.c src\htt_m4a.c" || exit /b 1
call :t m4b    "tests\m4b.c src\wmi_m4b.c" || exit /b 1
call :t m4c    "tests\m4c.c src\mhi_host.c src\ce_m3a.c src\wlfw_m2.c src\wmi_m3b.c src\wmi_m4b.c src\wmi_m4c.c" || exit /b 1
call :t m4d    "tests\m4d.c src\wmi_m4d.c src\wmi_m4b.c" || exit /b 1
call :t m5a    "tests\m5a.c src\wmi_m5a.c" || exit /b 1
call :t m5a2   "tests\m5a2.c src\wmi_m5a2.c" || exit /b 1
call :t m5b    "tests\m5b.c src\wmi_m5b.c src\rsn.c src\wmi_m5a.c" || exit /b 1
call :t m5c    "tests\m5c.c src\rx_m5c.c src\htt_m4a.c src\wmi_m5a2.c src\wmi_m5b.c src\rsn.c src\wmi_m5a.c" || exit /b 1
call :t m5c2   "tests\m5c2.c src\tx_m5c2.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t m5c3   "tests\m5c3.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t ndis   "tests\ndis.c src\ndis_m5c.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t tx3    "tests\tx3.c src\tx_m5c3.c src\tx_m5c2.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t wpa    "tests\m6.c src\rsn.c src\wpa.c src\wpa_cng.c" || exit /b 1
call :t m6st   "tests\m6st.c src\m6_step.c" || exit /b 1
call :t m6rsn  "tests\m6rsn.c src\rsn.c src\wmi_m5b.c src\wmi_m5a.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t m6key  "tests\m6key.c src\wmi_m6.c src\wmi_m5b.c src\rsn.c src\wmi_m5a.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t bar    "/I tests\mock tests\bar.c src\bar_windows.c src\boot_mmio_windows.c src\wcn.c" || exit /b 1
call :t m6g    "tests\m6g.c src\rx_pn.c src\m6_rekey.c src\wpa.c src\wpa_cng.c src\rsn.c src\tx_m5c3.c src\rx_m5c.c src\htt_m4a.c" || exit /b 1
call :t reo    "tests\reo.c src\reo_cmd.c src\wmi_m5a2.c" || exit /b 1
call :t m7     "tests\m7.c src\wmi_m7.c src\wmi_m5a2.c" || exit /b 1
call :t r1     "tests\r1.c src\d5b_r1.c src\mhi_host.c" || exit /b 1
call :t gate   "/DWCN_GATE_TEST /I tests\mock tests\gate.c src\boot_mmio_windows.c" || exit /b 1
echo === dma with OEM wlanfw20.mbn ===
"%W%\dma.exe" "<root>\NCM865-Win10-Codex-Handoff\vendor\New\Wlan\wlanfw20.mbn" || (echo FAIL dma-fw & exit /b 1)
echo ALL MODEL TESTS PASS
exit /b 0
:t
echo === %1 ===
mkdir "%W%\%1"
cl %F% /Fo"%W%\%1\\" /Fe"%W%\%1.exe" %~2 || (echo BUILD FAIL %1 & exit /b 1)
"%W%\%1.exe" || (echo RUN FAIL %1 & exit /b 1)
exit /b 0









