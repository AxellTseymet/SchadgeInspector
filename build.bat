@echo off
cd /d "%~dp0"
setlocal

set OUT=SchadgeInspector
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

set CXX=g++
set WR=windres

where %CXX% >nul 2>&1
if errorlevel 1 (
    echo [ERR] g++ not found in PATH.
    pause
    exit /b 1
)

where %WR% >nul 2>&1
if errorlevel 1 (
    echo [ERR] windres not found in PATH.
    pause
    exit /b 1
)

set RES_OBJ=
if exist app.rc (
    %WR% app.rc -O coff -o "%OUT%\app.res"
    if errorlevel 1 (
        echo [ERR] windres failed.
        pause
        exit /b 1
    )
    set RES_OBJ=%OUT%\app.res
)

%CXX% -std=c++20 -O2 -mwindows -static -static-libgcc -static-libstdc++ -DUNICODE -D_UNICODE -DNOMINMAX -D_WIN32_IE=0x0600 -D_WIN32_WINNT=0x0601 -finput-charset=utf-8 -fexec-charset=utf-8 main.cpp "%RES_OBJ%" -o "%OUT%\SchadgeInspector.exe" -lcomctl32 -lshlwapi -lshell32 -lversion -lbcrypt -lwintrust -lcrypt32 -lcomdlg32 -ladvapi32 -lgdi32 -luser32 -lole32 -luuid -liphlpapi -lpsapi -lws2_32
if errorlevel 1 (
    echo [ERR] Build failed.
    if exist "%OUT%\app.res" del /q "%OUT%\app.res" >nul 2>&1
    pause
    exit /b 1
)

if exist "%OUT%\app.res" del /q "%OUT%\app.res" >nul 2>&1
if exist README.txt copy /y README.txt "%OUT%\README.txt" >nul
if exist LICENSE.txt (
    copy /y LICENSE.txt "%OUT%\LICENSE.txt" >nul
) else if exist LICENSE (
    copy /y LICENSE "%OUT%\LICENSE.txt" >nul
)

echo [OK] Ready: %CD%\%OUT%
pause
