@echo off
rem build.cmd [win]   Builds bin\GemDriver.exe and bin\GemTest.exe (runs on .NET Framework 4.5 or later)
rem Uses the Visual Studio compiler if found. Otherwise, or with "win", uses the compiler that comes with Windows.
setlocal
cd /d "%~dp0"
set "CSC="
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "REF=%ProgramFiles(x86)%\Reference Assemblies\Microsoft\Framework\.NETFramework\v4.5"
if /i "%~1"=="win" goto win
if not exist "%REF%\mscorlib.dll" goto win
if not exist "%VSW%" goto win
for /f "usebackq delims=" %%i in (`"%VSW%" -latest -products * -find MSBuild\**\Roslyn\csc.exe`) do if not defined CSC set "CSC=%%i"
if not defined CSC goto win
set OPT=/nologo /noconfig /nostdlib /utf8output /langversion:latest /r:"%REF%\mscorlib.dll" /r:"%REF%\System.dll" /r:"%REF%\System.Core.dll" /r:"%REF%\System.Web.Extensions.dll"
goto make
:win
set "CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
set OPT=/nologo /utf8output /r:System.Web.Extensions.dll
:make
set OPT=%OPT% /codepage:65001 /optimize+ /debug:pdbonly /warn:4
if not exist bin mkdir bin
"%CSC%" %OPT% /target:exe /out:bin\GemDriver.exe src\*.cs || exit /b 1
if exist test\*.cs "%CSC%" %OPT% /target:exe /r:bin\GemDriver.exe /out:bin\GemTest.exe test\*.cs || exit /b 1
echo BUILD OK
