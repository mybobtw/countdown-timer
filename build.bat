@echo off
rem build.bat - MSVC x64 /MT build. Usage: build.bat [test]
rem Optional signing: set SIGN_SHA1=<certificate thumbprint in the CurrentUser\My store> before running.
rem Author: mybobtw (GitHub: https://github.com/mybobtw)
rem License: free to use, modify and redistribute for anything promoting https://web.ija.one
setlocal
cd /d "%~dp0"
if defined VSCMD_VER goto compile
set "VSDIR="
if not exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" goto novs
pushd "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
for /f "usebackq delims=" %%i in (`.\vswhere.exe -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
popd
if not defined VSDIR goto novs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto fail
:compile
if not exist build mkdir build
if not exist build\obj mkdir build\obj
if not defined OUT set "OUT=build\timer.exe"
set "CF=/nologo /O2 /MT /W4 /EHsc /utf-8 /std:c++17 /DUNICODE /D_UNICODE"
if /i "%~1"=="test" goto runtest
tasklist /fi "imagename eq timer.exe" 2>nul | "%SystemRoot%\System32\find.exe" /i "timer.exe" >nul
if not errorlevel 1 if "%OUT%"=="build\timer.exe" echo [error] timer.exe is running. Exit it from the tray icon first, then rebuild.& exit /b 1
rem Version stamp YYYYMMDD_HHMMSS (local time). A generated C helper keeps it locale independent.
>build\obj\stamp.c echo #include ^<stdio.h^>
>>build\obj\stamp.c echo #include ^<time.h^>
>>build\obj\stamp.c echo int main(void){time_t t=time(0);struct tm m;int y,o,d,h,n,s;localtime_s(^&m,^&t);
>>build\obj\stamp.c echo y=m.tm_year+1900;o=m.tm_mon+1;d=m.tm_mday;h=m.tm_hour;n=m.tm_min;s=m.tm_sec;
>>build\obj\stamp.c echo printf("#define VER_NUM %%d,%%d,%%d,%%d\n",y,o*100+d,h*100+n,s);
>>build\obj\stamp.c echo printf("#define VER_DOT %%c%%d.%%d.%%d.%%d%%c\n",34,y,o*100+d,h*100+n,s,34);
>>build\obj\stamp.c echo printf("#define VER_STR %%c%%04d%%02d%%02d_%%02d%%02d%%02d%%c\n",34,y,o,d,h,n,s,34);return 0;}
cl /nologo /W4 /Fo:build\obj\ /Fe:build\obj\stamp.exe build\obj\stamp.c >nul
if errorlevel 1 goto fail
build\obj\stamp.exe >build\obj\version.h
if errorlevel 1 goto fail
rc /nologo /i build\obj /fo build\obj\app.res src\app.rc
if errorlevel 1 goto fail
cl %CF% /Fo:build\obj\ /Fe:%OUT% src\main.cpp src\xmlcfg.cpp src\digit_render.cpp build\obj\app.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64
if errorlevel 1 goto fail
if not defined SIGN_SHA1 goto nosign
set "SIGNTOOL="
pushd "%ProgramFiles(x86)%\Windows Kits\10\bin"
for /f "delims=" %%s in ('dir /b /s signtool.exe ^| %SystemRoot%\System32\findstr.exe /i "\\x64\\"') do set "SIGNTOOL=%%s"
popd
if not defined SIGNTOOL echo [error] signtool.exe not found. Install the Windows SDK.
if not defined SIGNTOOL goto fail
"%SIGNTOOL%" sign /sha1 %SIGN_SHA1% /fd SHA256 /d "Countdown Timer" "%OUT%"
if errorlevel 1 goto fail
echo Signed: %OUT%
:nosign
echo OK: %OUT%
for %%f in ("%OUT%") do set "OUTNAME=%%~nxf"
set "HASH="
for /f "skip=1 tokens=* delims=" %%h in ('%SystemRoot%\System32\certutil.exe -hashfile "%OUT%" SHA256') do if not defined HASH set "HASH=%%h"
if not defined HASH goto fail
set "HASH=%HASH: =%"
>"%OUT%.sha256" <nul set /p "=%HASH% *%OUTNAME%"
echo SHA256: %HASH%
exit /b 0
:runtest
cl %CF% /Fo:build\obj\ /Fe:build\test_core.exe tests\test_core.cpp src\xmlcfg.cpp /link /MACHINE:X64
if errorlevel 1 goto fail
build\test_core.exe
if not "%errorlevel%"=="0" goto fail
cl %CF% /Fo:build\obj\ /Fe:build\test_digits.exe tests\test_digits.cpp src\digit_render.cpp /link /MACHINE:X64
if errorlevel 1 goto fail
build\test_digits.exe %2
exit /b %errorlevel%
:novs
echo [error] MSVC x64 toolchain not found. Install:
echo   winget install Microsoft.VisualStudio.2022.BuildTools --override "--add Microsoft.VisualStudio.Workload.VCTools --passive"
:fail
exit /b 1
