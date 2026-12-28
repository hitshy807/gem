@echo off
rem build_samples.cmd [x64^|x86]  Builds C, C++, C# samples and the XGEM-style samples (C#, VB, MFC) into bin\x64 or x86. Run build.cmd first: they use GemDriver.lib and XGemNet.dll
setlocal
cd /d "%~dp0"
set "ARCH=%~1"
if not defined ARCH set "ARCH=x64"
set "OUT=bin\%ARCH%"
set "NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319"
if not exist %OUT% mkdir %OUT%
rem MFC is an optional part of Visual Studio. The newest toolset that has it is used, once with Unicode and once with multi-byte characters. It comes first because a second vcvarsall call does not switch to another Visual Studio
set "MFC="
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -products * -find VC\Tools\MSVC\*\atlmfc\lib\%ARCH%\nafxcw.lib`) do for %%d in ("%%~dpi..\..\..") do if exist "%%~fd\bin\Hostx64\%ARCH%\cl.exe" (set "MFC=%%~nxd" & set "VC=%%~dpd..\..\Auxiliary\Build\vcvarsall.bat")
if not defined MFC echo MFC not found: xgem_sample_mfc.exe skipped & goto nomfc
setlocal
call "%VC%" %ARCH% -vcvars_ver=%MFC% >nul 2>nul
cl /nologo /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0601 xgem\sample\SampleMfc.cpp /Fo%OUT%\ /Fe%OUT%\xgem_sample_mfc.exe /link /subsystem:windows /entry:wWinMainCRTStartup || exit /b 1
cl /nologo /EHsc /W4 /WX /O2 /MT /D_MBCS /D_WIN32_WINNT=0x0601 xgem\sample\SampleMfc.cpp /Fo%OUT%\ /Fe%OUT%\xgem_sample_mfc_mbcs.exe /link /subsystem:windows || exit /b 1
del %OUT%\*.obj
endlocal
:nomfc
set "VC="
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -find VC\Auxiliary\Build\vcvarsall.bat`) do set "VC=%%i"
if not defined VC echo Visual C++ not found & exit /b 1
call "%VC%" %ARCH% >nul 2>nul
cl /nologo /EHsc /W4 /O2 /MT /utf-8 client_cpp\sample.cpp /Fo%OUT%\ /Fe%OUT%\sample_cpp.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 client_c\sample.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\sample_c.exe || exit /b 1
cl /nologo /EHsc /W4 /O2 /MT /utf-8 client_cpp\sample_gem300.cpp /Fo%OUT%\ /Fe%OUT%\sample_gem300_cpp.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 client_c\sample_gem300.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\sample_gem300_c.exe || exit /b 1
"%NET%\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\sample_cs.exe client_cs\GemClient.cs client_cs\Sample.cs || exit /b 1
"%NET%\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\sample_gem300_cs.exe client_cs\GemClient.cs client_cs\SampleGem300.cs || exit /b 1
"%NET%\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\client_ui_test.exe client_cs\GemClient.cs test\client\client_ui_test.cs || exit /b 1
cl /nologo /EHsc /W4 /O2 /MT /utf-8 test\client\client_cpp_test.cpp /Fo%OUT%\ /Fe%OUT%\client_cpp_test.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 test\client_c_test.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\client_c_test.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL client_c\sample.c /Fo%OUT%\ /Fe%OUT%\sample_c_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL client_c\sample_gem300.c /Fo%OUT%\ /Fe%OUT%\sample_gem300_c_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL test\client_c_test.c /Fo%OUT%\ /Fe%OUT%\client_c_test_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 test\strip_c_test.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\strip_c_test.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL test\strip_c_test.c /Fo%OUT%\ /Fe%OUT%\strip_c_test_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
cl /nologo /EHsc /W4 /O2 /MT /utf-8 test\client\strip_cpp_test.cpp /Fo%OUT%\ /Fe%OUT%\strip_cpp_test.exe || exit /b 1
"%NET%\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\strip_cs_test.exe client_cs\GemClient.cs test\client\strip_cs_test.cs || exit /b 1
del %OUT%\*.obj
rem XGEM-style samples (xgem\sample)
copy /y xgem\sample\Eq.cfg %OUT%\ >nul
"%NET%\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /target:winexe /r:%OUT%\XGemNet.dll /out:%OUT%\xgem_sample_cs.exe xgem\sample\SampleCs.cs || exit /b 1
"%NET%\vbc.exe" /nologo /platform:%ARCH% /codepage:65001 /target:winexe /optionstrict+ /r:%OUT%\XGemNet.dll,System.dll,System.Drawing.dll,System.Windows.Forms.dll /out:%OUT%\xgem_sample_vb.exe xgem\sample\SampleVb.vb || exit /b 1
"%NET%\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /r:%OUT%\XGemNet.dll /out:%OUT%\xgem_net_test.exe test\client\xgem_net_test.cs test\peer\*.cs || exit /b 1
echo SAMPLES OK %ARCH%
