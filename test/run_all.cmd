@echo off
rem run_all.cmd  Runs every self test that needs only this folder (about 3 minutes)
cd /d "%~dp0.."
set BAD=0
bin\GemUnit.exe || set BAD=1
for %%t in (codec hsms gem spool more serial serialnoise gem300 gem300rand fuzz "soak 40") do bin\GemTest.exe %%~t || set BAD=1
if %BAD%==1 (echo FAILED) else echo ALL PASS
