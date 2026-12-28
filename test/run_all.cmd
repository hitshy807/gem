@echo off
rem run_all.cmd  Runs every self test that needs only this folder: GemDriver.exe first, then GemDriver.dll 64-bit and 32-bit (about 18 minutes). The last three need Python 3
cd /d "%~dp0.."
set BAD=0
set GEMTEST_DRIVER=
bin\GemUnit.exe || set BAD=1
call :suite
for %%a in (x64 x86) do if exist bin\%%a\GemDllTest.exe call :dll %%a
set GEMTEST_DRIVER=
python -c "" >nul 2>nul || (echo Python not found: network.py and strip_bindings.py skipped & goto end)
set PYTHONIOENCODING=utf-8
python test\network.py || set BAD=1
for %%a in (x64 x86) do if exist bin\%%a\strip_c_test.exe python test\strip_bindings.py %%a || set BAD=1
:end
if %BAD%==1 (echo FAILED) else echo ALL PASS
exit /b %BAD%

:dll
echo ---- GemDriver.dll %1
bin\%1\GemDllTest.exe || set BAD=1
bin\%1\GemXgemTest.exe || set BAD=1
if exist bin\%1\xgem_net_test.exe bin\%1\xgem_net_test.exe || set BAD=1
set GEMTEST_DRIVER=%1\GemDllHost.exe
:suite
for %%t in (codec hsms gem spool more serial serialnoise gem300 gem300rand fuzz "soak 40") do bin\GemTest.exe %%~t || set BAD=1
exit /b
