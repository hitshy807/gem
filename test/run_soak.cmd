@echo off
rem run_soak.cmd [hours] [dll]  long run test with random disconnects (default 72). dll = GemDriver.dll instead of GemDriver.exe
cd /d "%~dp0.."
set "H=%~1"
if not defined H set H=72
if /i "%~2"=="dll" set "GEMTEST_DRIVER=x64\GemDllHost.exe"
set /a SEC=H*3600
bin\GemTest.exe soak %SEC%
pause
