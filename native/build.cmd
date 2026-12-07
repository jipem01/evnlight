@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "log=%CD%\compilation.log"
set "result=1"
set "nopause="
if /i "%~1"=="--no-pause" set "nopause=1"
echo Compilation de evnlight C++ > "%log%"
echo Journal : "%log%"
rem Prefer the actual toolchain over Chocolatey's launcher.
set "bin=%ChocolateyInstall%\lib\mingw\tools\install\mingw64\bin"
if not exist "%bin%\g++.exe" set "bin=%ProgramData%\chocolatey\lib\mingw\tools\install\mingw64\bin"
if exist "%bin%\g++.exe" if exist "%bin%\windres.exe" set "PATH=%bin%;%PATH%"
where g++.exe >> "%log%" 2>&1 || goto :missing
where windres.exe >> "%log%" 2>&1 || goto :missing
set "stage=%CD%\build-%RANDOM%-%RANDOM%"
mkdir "%stage%" >> "%log%" 2>&1 || goto :end
echo [1/2] Preparation de l'icone et des presets...
windres.exe -O coff evnlight.rc -o "%stage%\resources.o" >> "%log%" 2>&1
if errorlevel 1 goto :cleanup
echo [2/2] Compilation et edition des liens...
g++.exe -std=c++17 -Os -s -static -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -finput-charset=UTF-8 evnlight.cpp "%stage%\resources.o" -o "%stage%\evnlight.exe" -lwinusb -lcfgmgr32 -lcrypt32 -lshell32 -lgdi32 -ladvapi32 >> "%log%" 2>&1
if errorlevel 1 goto :cleanup
move /y "%stage%\evnlight.exe" "..\evnlight.exe" >> "%log%" 2>&1
if errorlevel 1 goto :cleanup
set "result=0"
echo Compilation reussie : "%~dp0..\evnlight.exe"
:cleanup
if exist "%stage%\resources.o" del /q "%stage%\resources.o"
if exist "%stage%\evnlight.exe" del /q "%stage%\evnlight.exe"
rd "%stage%"
goto :end
:missing
echo Outil manquant. Verifier que MinGW-w64 fournit g++.exe et windres.exe. >> "%log%"
:end
if not "%result%"=="0" type "%log%"
popd
if not defined nopause pause
exit /b %result%
