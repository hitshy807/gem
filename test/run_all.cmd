@echo off
rem run_all.cmd  Runs every self test that needs only this folder (about 2 minutes)
cd /d "%~dp0.."
set BAD=0
for %%t in (codec hsms gem spool more serial serialnoise gem300 gem300rand "soak 40") do bin\GemTest.exe %%~t || set BAD=1
if %BAD%==1 (echo FAILED) else echo ALL PASS
