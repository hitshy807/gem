@echo off
rem build_samples.cmd [x64^|x86]  Builds C, C++, C# samples into bin\x64 or x86. Run build.cmd first: the *_dll.exe samples link GemDriver.lib
setlocal
cd /d "%~dp0"
set "ARCH=%~1"
if not defined ARCH set "ARCH=x64"
set "VC="
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -find VC\Auxiliary\Build\vcvarsall.bat`) do set "VC=%%i"
if not defined VC echo Visual C++ not found & exit /b 1
call "%VC%" %ARCH% >nul 2>nul
set "OUT=bin\%ARCH%"
if not exist %OUT% mkdir %OUT%
cl /nologo /EHsc /W4 /O2 /MT /utf-8 client_cpp\sample.cpp /Fo%OUT%\ /Fe%OUT%\sample_cpp.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 client_c\sample.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\sample_c.exe || exit /b 1
cl /nologo /EHsc /W4 /O2 /MT /utf-8 client_cpp\sample_gem300.cpp /Fo%OUT%\ /Fe%OUT%\sample_gem300_cpp.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 client_c\sample_gem300.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\sample_gem300_c.exe || exit /b 1
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\sample_cs.exe client_cs\GemClient.cs client_cs\Sample.cs || exit /b 1
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\sample_gem300_cs.exe client_cs\GemClient.cs client_cs\SampleGem300.cs || exit /b 1
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /warn:4 /platform:%ARCH% /codepage:65001 /r:System.Web.Extensions.dll /out:%OUT%\client_ui_test.exe client_cs\GemClient.cs test\client\client_ui_test.cs || exit /b 1
cl /nologo /EHsc /W4 /O2 /MT /utf-8 test\client\client_cpp_test.cpp /Fo%OUT%\ /Fe%OUT%\client_cpp_test.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 test\client_c_test.c client_c\gem_client.c /Fo%OUT%\ /Fe%OUT%\client_c_test.exe || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL client_c\sample.c /Fo%OUT%\ /Fe%OUT%\sample_c_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL client_c\sample_gem300.c /Fo%OUT%\ /Fe%OUT%\sample_gem300_c_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
cl /nologo /W4 /O2 /MT /utf-8 /DGEM_USE_DLL test\client_c_test.c /Fo%OUT%\ /Fe%OUT%\client_c_test_dll.exe /link %OUT%\GemDriver.lib || exit /b 1
del %OUT%\*.obj
echo SAMPLES OK %ARCH%
