@echo off
setlocal
rem Run in an x64 VS or EWDK developer prompt with the matching WDK installed.
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" if /i not "%Platform%"=="x64" goto :environment
where cl.exe >nul 2>nul || goto :environment
where lib.exe >nul 2>nul || goto :environment
set "kit=%WindowsSdkDir%"
set "ver=%WindowsSDKVersion%"
if "%ver:~-1%"=="\" set "ver=%ver:~0,-1%"
set "inc=%kit%\Include\%ver%"
set "wdf=%kit%\Include\wdf\kmdf\1.31"
if not exist "%inc%\km\ntddk.h" goto :environment
if not exist "%wdf%\wdf.h" goto :environment
pushd "%~dp0" || exit /b 1
if not exist build mkdir build
if not exist build goto :failed
rem Remove a stale success artifact even when the new compilation fails.
if exist build\wcn-core.lib del /q build\wcn-core.lib
if exist build\wcn-core.lib goto :failed
for %%F in (wcn bss bhie pci_windows bar_windows firmware_windows boot_protocol boot_dma_windows boot_mmio_windows mhi_host mhi_host_windows wdi_miniport) do (
    cl.exe /nologo /c /TC /kernel /Zp8 /Gz /Zl /W4 /D_AMD64_ /DAMD64 /DNDIS_MINIPORT_DRIVER=1 /DNDIS650_MINIPORT=1 /D_KERNEL_MODE /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=0x0A000008 /DKMDF_VERSION_MAJOR=1 /DKMDF_VERSION_MINOR=31 /I"%inc%\km" /I"%inc%\shared" /I"%inc%\km\crt" /I"%wdf%" /Fo"build\%%F.obj" "src\%%F.c"
    if errorlevel 1 goto :failed
)
lib.exe /nologo /machine:x64 /out:build\wcn-core.lib build\wcn.obj build\bss.obj build\bhie.obj build\pci_windows.obj build\bar_windows.obj build\firmware_windows.obj build\boot_protocol.obj build\boot_dma_windows.obj build\boot_mmio_windows.obj build\mhi_host.obj build\mhi_host_windows.obj build\wdi_miniport.obj
if errorlevel 1 goto :failed
popd
exit /b 0
:failed
popd
exit /b 1
:environment
echo Required: x64 developer prompt, WindowsSdkDir, WindowsSDKVersion and matching WDK with KMDF 1.31 headers.
exit /b 2
