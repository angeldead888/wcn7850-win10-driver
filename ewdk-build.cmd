@echo off
call "<root>\ewdk-build-tools.tmp\BuildEnv\SetupBuildEnv.cmd" amd64
call "<root>\ewdk-build-tools.tmp\BuildEnv\SetupVSEnv.cmd"
cd /d "<root>\NCM865-Win10-Codex-Handoff"
"<root>\ewdk-build-tools.tmp\Program Files\Microsoft Visual Studio\2019\BuildTools\MSBuild\Current\Bin\amd64\MSBuild.exe" WCN7850\wcn7850.vcxproj /t:Rebuild /p:SignMode=Off "/p:WindowsSdkDir=%WDKContentRoot%\" /p:Configuration=Debug /p:Platform=x64 /bl:wcn7850-build.binlog /nologo
exit /b %errorlevel%



