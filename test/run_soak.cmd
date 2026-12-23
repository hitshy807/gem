@echo off
rem run_soak.cmd [hours]  long run test with random disconnects (default 72)
cd /d "%~dp0.."
set "H=%~1"
if not defined H set H=72
set /a SEC=H*3600
bin\GemTest.exe soak %SEC%
pause
