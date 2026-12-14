@echo off
call "<root>\ewdk-build-tools.tmp\BuildEnv\SetupBuildEnv.cmd" amd64 >nul
@echo off
cd /d "<root>\NCM865-Win10-Codex-Handoff\WCN7850"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\ref-layout.ps1 -IncludeRoot G: -Version 0.7.0.67 -Set m7 -Work "%~dp0layout-msvc"
exit /b %errorlevel%

