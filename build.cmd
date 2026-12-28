@echo off
rem build.cmd [x64^|x86^|all]  Builds bin\GemDriver.exe and bin\x64 or x86\GemDriver.dll (C++17, no external libraries), and the test programs
rem all = both DLLs, and the 64-bit GemDriver.exe
rem Needs Visual Studio 2019 or later with "Desktop development with C++". The 14.4x toolset is used if installed (its programs also run on Windows 7).
setlocal
cd /d "%~dp0"
set "ARCH=%~1"
if not defined ARCH set "ARCH=x64"
if /i "%ARCH%"=="all" (
  call "%~f0" x86 || exit /b 1
  call "%~f0" x64
  exit /b
)
set "VC="
set "VER="
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -find VC\Auxiliary\Build\vcvarsall.bat`) do set "VC=%%i"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -products * -find VC\Tools\MSVC\14.4*\bin\Hostx64\%ARCH%\cl.exe`) do for %%d in ("%%~dpi..\..\..") do (set "VER=%%~nxd" & set "VC=%%~dpd..\..\Auxiliary\Build\vcvarsall.bat")
if not defined VC echo Visual C++ not found & exit /b 1
if defined VER (call "%VC%" %ARCH% -vcvars_ver=%VER% >nul 2>nul) else (call "%VC%" %ARCH% >nul 2>nul)
set "OBJ=bin\obj_%ARCH%"
if not exist %OBJ%\src mkdir %OBJ%\src
if not exist %OBJ%\dll mkdir %OBJ%\dll
if not exist bin\%ARCH% mkdir bin\%ARCH%
set OPT=/nologo /std:c++17 /EHsc /W4 /WX /O2 /MT /utf-8 /MP
cl %OPT% /c src\*.cpp /Fo%OBJ%\src\ || exit /b 1
link /nologo /out:bin\GemDriver.exe %OBJ%\src\*.obj ws2_32.lib advapi32.lib || exit /b 1
move /y %OBJ%\src\main.obj %OBJ%\main.obj >nul
rem The DLL is the same driver, with the C functions of client_c and the XGEM-named functions (dll\xgem.cpp) compiled in
cl %OPT% /DGEM_DLL_BUILD /c dll\*.cpp /Fo%OBJ%\dll\ || exit /b 1
cl /nologo /W4 /WX /O2 /MT /utf-8 /DGEM_DLL_BUILD /c client_c\gem_client.c /Fo%OBJ%\dll\ || exit /b 1
link /nologo /dll /def:dll\GemDriver.def /out:bin\%ARCH%\GemDriver.dll %OBJ%\dll\*.obj %OBJ%\src\*.obj ws2_32.lib advapi32.lib || exit /b 1
del bin\%ARCH%\GemDriver.exp
set "CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
if exist xgem\XGemNet.cs "%CSC%" /nologo /utf8output /codepage:65001 /optimize+ /warn:4 /warnaserror+ /nowarn:1591 /target:library /doc:bin\%ARCH%\XGemNet.xml /out:bin\%ARCH%\XGemNet.dll xgem\XGemNet.cs || exit /b 1
if not exist test\unit.cpp goto done
cl %OPT% /c test\unit.cpp test\host.cpp /Fo%OBJ%\ || exit /b 1
link /nologo /out:bin\GemUnit.exe %OBJ%\unit.obj %OBJ%\src\*.obj ws2_32.lib advapi32.lib || exit /b 1
rem GemHost.exe plays the customer host by hand, to try an equipment program on this PC
link /nologo /out:bin\GemHost.exe %OBJ%\host.obj %OBJ%\src\*.obj ws2_32.lib advapi32.lib || exit /b 1
cl %OPT% /c test\dll_host.cpp test\dll_test.cpp test\xgem_test.cpp /Fo%OBJ%\ || exit /b 1
link /nologo /out:bin\%ARCH%\GemDllHost.exe %OBJ%\dll_host.obj %OBJ%\src\*.obj bin\%ARCH%\GemDriver.lib ws2_32.lib advapi32.lib || exit /b 1
link /nologo /out:bin\%ARCH%\GemDllTest.exe %OBJ%\dll_test.obj %OBJ%\src\*.obj bin\%ARCH%\GemDriver.lib ws2_32.lib advapi32.lib || exit /b 1
link /nologo /out:bin\%ARCH%\GemXgemTest.exe %OBJ%\xgem_test.obj %OBJ%\src\*.obj bin\%ARCH%\GemDriver.lib ws2_32.lib advapi32.lib || exit /b 1
rem The test counterpart (customer host and equipment program roles) is separate C# code
"%CSC%" /nologo /utf8output /codepage:65001 /optimize+ /warn:4 /r:System.Web.Extensions.dll /target:exe /out:bin\GemTest.exe test\*.cs test\peer\*.cs || exit /b 1
:done
rmdir /s /q %OBJ%
echo BUILD OK %ARCH% %VCToolsVersion%
