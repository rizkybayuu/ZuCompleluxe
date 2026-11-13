@echo off
setlocal EnableDelayedExpansion
cd /d "%~dp0"

REM Close previous running instances if any
taskkill /f /im ZuCompleluxe.exe >nul 2>&1

echo =======================================================
echo    ZuCompleluxe v0.7 Full - Native Standalone App Builder
echo    Zero Python Runtime - Self-Contained Binary
echo =======================================================
echo.

if not exist ".build" mkdir ".build" >nul 2>&1
if not exist "res" mkdir "res" >nul 2>&1
del /f /q .build\zucompleluxe_res.o >nul 2>&1

REM Setup GCC Toolchain PATH
set "TOOLCHAIN_BIN="
if exist "tools\w64devkit\bin\gcc.exe" (
    set "TOOLCHAIN_BIN=%~dp0tools\w64devkit\bin"
    set "PATH=%~dp0tools\w64devkit\bin;!PATH!"
)

where gcc.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] GCC compiler not found in tools\w64devkit or system PATH.
    if "%~1"=="" pause
    exit /b 1
)

where windres.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] windres resource compiler not found.
    if "%~1"=="" pause
    exit /b 1
)

echo [0/3] Rebuilding core sidecar modules (bin\modules\...)...
if not exist "bin\modules" mkdir "bin\modules" >nul 2>&1
gcc.exe -m32 -O2 -s -shared -Wall -Werror=int-conversion -DZUCOMPLELUXE_VERSION="\"v0.7\"" -DTARGET_W=1200 -DTARGET_H=675 -o "bin\modules\zumadllchecker.dll" "src\zumadllchecker.dll.c" -static -lversion -luxtheme -ldwmapi -lgdi32 -luser32 -ladvapi32 -lshell32 -lkernel32 -Wl,--kill-at -Wl,--no-insert-timestamp -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumadllchecker.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -s -shared -Wall -Werror=int-conversion -o "bin\modules\zumacplxcredit.dll" "src\zumacplxcredit.dll.c" -static -Wl,--kill-at -Wl,--no-insert-timestamp -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumacplxcredit.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -s -shared -Wall -Werror=int-conversion -o "bin\modules\zumatestingkit.dll" "src\zumatestingkit.dll.c" -static -Wl,--kill-at -Wl,--no-insert-timestamp -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumatestingkit.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -s -shared -Wall -Werror=int-conversion -DTARGET_W=1200 -DTARGET_H=675 -o "bin\modules\zumareshandler.dll" "src\zumareshandler.dll.c" -static -luser32 -lgdi32 -Wl,--kill-at -Wl,--no-insert-timestamp -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumareshandler.dll
    if "%~1"=="" pause
    exit /b 1
)
echo [OK] Sidecar modules updated in bin\modules\.
echo.

echo [1/3] Compiling embedded Win32 resources (res\zucompleluxe.rc)...
windres.exe -i res\zucompleluxe.rc -o .build\zucompleluxe_res.o
if errorlevel 1 (
    echo [ERROR] Resource compilation failed.
    pause
    exit /b 1
)
echo [OK] Resources compiled: .build\zucompleluxe_res.o
echo.

echo [2/3] Compiling standalone native binary (ZuCompleluxe.exe)...
gcc.exe -O2 -s -mwindows -D_WIN32_WINNT=0x0600 ^
    src\app\zc_main.c ^
    src\app\zc_clay_ui.c ^
    src\app\zc_config.c ^
    src\app\zc_menu.c ^
    src\app\zc_update.c ^
    src\app\zc_pe_patcher.c ^
    src\app\zc_pe_core.c ^
    src\app\zc_pe_verifier.c ^
    src\app\zc_resource.c ^
    src\app\zc_asset_patcher.c ^
    src\app\zc_image_scaler.c ^
    .build\zucompleluxe_res.o ^
    -o "ZuCompleluxe.exe" ^
    -luser32 -lgdi32 -lcomctl32 -lshell32 -lole32 -luuid -ldwmapi -luxtheme -lwininet -lz -lgdiplus -lshlwapi -lcrypt32 -ladvapi32

if errorlevel 1 (
    echo [ERROR] Native application compilation failed.
    if "%~1"=="" pause
    exit /b 1
)

echo [3/3] Verifying generated executable...
if not exist "ZuCompleluxe.exe" (
    echo [ERROR] Output file ZuCompleluxe.exe was not created.
    pause
    exit /b 1
)

for %%A in ("ZuCompleluxe.exe") do set "APP_SIZE=%%~zA"
echo.
echo =======================================================
echo  [SUCCESS] ZuCompleluxe.exe created successfully!
echo          Size: !APP_SIZE! bytes (~4.2 MB)
echo          Architecture: Native Win32 x86 (Pure C99)
echo          GUI: nicbarker/clay + Atkinson Hyperlegible ^& JetBrains Mono (Dark/Light)
echo          Dependencies: 0 (Zero Python, Zero Pip)
echo =======================================================
echo.
if "%~1"=="" timeout /t 3 >nul 2>&1
exit /b 0
