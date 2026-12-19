@echo off
cd /d "%~dp0"

where g++ >nul 2>&1
if errorlevel 1 (
    echo [ERR] g++ not found in PATH.
    pause
    exit /b 1
)

set RES_OBJ=
if exist app.rc (
    where windres >nul 2>&1
    if errorlevel 1 (
        echo [WARN] windres not found; building without app.rc.
    ) else (
        windres app.rc -O coff -o app.res
        if errorlevel 1 (
            echo [ERR] windres failed.
            pause
            exit /b 1
        )
        set RES_OBJ=app.res
    )
) else (
    echo [WARN] app.rc not found; building without resources.
)

g++ -std=c++20 -O2 -mwindows -DUNICODE -D_UNICODE -DNOMINMAX -D_WIN32_IE=0x0600 -D_WIN32_WINNT=0x0601 -finput-charset=utf-8 -fexec-charset=utf-8 main.cpp %RES_OBJ% -o SchadgeInspector.exe -lcomctl32 -lshlwapi -lshell32 -lbcrypt -lwintrust -lcrypt32 -lcomdlg32 -ladvapi32 -lgdi32 -luser32 -lole32 -luuid -liphlpapi -lpsapi -lws2_32
if errorlevel 1 (
    echo [ERR] Build failed.
    if exist app.res del /q app.res >nul 2>&1
    pause
    exit /b 1
)

if exist app.res del /q app.res >nul 2>&1
echo [OK] SchadgeInspector.exe built.
pause