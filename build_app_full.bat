@echo off
setlocal EnableDelayedExpansion
cd /d "%~dp0"

REM Close previous running instances if any
taskkill /f /im ZuCompleluxe.exe >nul 2>&1

echo =======================================================
echo    ZuCompleluxe v0.8.0.4 Full - Native Standalone App Builder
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

echo [0/4] Rebuilding core sidecar modules and .zdll packer...
if not exist "bin\modules" mkdir "bin\modules" >nul 2>&1
if not exist ".build\packed_modules" mkdir ".build\packed_modules" >nul 2>&1

gcc.exe -O2 -s -Wall -Wextra -Werror builder\zc_zdll_pack.c -o .build\zc_zdll_pack.exe -lz
if errorlevel 1 (
    echo [ERROR] Failed to build zc_zdll_pack helper
    if "%~1"=="" pause
    exit /b 1
)

if exist "builder\libwebp\lib\libwebpdecoder.a" (
    gcc.exe -O2 -s -Wall -Wextra -Werror -DZC_HAS_WEBP -Isrc -Ibuilder\libwebp\include builder\zc_fullgame_gen.c src\zumawebp_player.c -o .build\zc_fullgame_gen.exe builder\libwebp\lib\libwebpdemux.a builder\libwebp\lib\libwebpdecoder.a -lz
) else (
    gcc.exe -O2 -s -Wall -Wextra -Werror builder\zc_fullgame_gen.c -o .build\zc_fullgame_gen.exe -lz
)
if errorlevel 1 (
    echo [ERROR] Failed to build zc_fullgame_gen helper
    if "%~1"=="" pause
    exit /b 1
)
.build\zc_fullgame_gen.exe full
if errorlevel 1 (
    echo [ERROR] Failed to generate adaptive Full-Game manifest
    if "%~1"=="" pause
    exit /b 1
)

gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -DZUCOMPLELUXE_VERSION="\"v0.8.0.4\"" -DTARGET_W=1200 -DTARGET_H=675 -o "bin\modules\zumadllchecker.dll" "src\zumadllchecker.dll.c" -static -lversion -lgdi32 -luser32 -ladvapi32 -lshell32 -lkernel32 -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumadllchecker.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -o "bin\modules\zumacplxcredit.dll" "src\zumacplxcredit.dll.c" -static -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumacplxcredit.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -o "bin\modules\zumatestingkit.dll" "src\zumatestingkit.dll.c" -static -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumatestingkit.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -DTARGET_W=1200 -DTARGET_H=675 -o "bin\modules\zumareshandler.dll" "src\zumareshandler.dll.c" -static -luser32 -lgdi32 -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumareshandler.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumapriority.dll" "src\zumapriority.c" "src\zumapriority.def" -static -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumapriority.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumablends.dll" "src\zumablends.c" "src\zumablends.def" -static -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumablends.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumapathattr.dll" "src\zumapathattr.dll.c" "src\zumapathattr.def" -static -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumapathattr.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumaextraoption.dll" "src\zumaextraoption.c" "src\zumaextraoption.def" -static -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumaextraoption.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumacolorblind.dll" "src\zumacolorblind.c" "src\zumacolorblind.def" -static -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumacolorblind.dll
    if "%~1"=="" pause
    exit /b 1
)
windres.exe -i res\zumaerrorreport.rc -o .build\zumaerrorreport_res.o
if errorlevel 1 (
    echo [ERROR] Resource compilation failed: zumaerrorreport.rc
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumaerrorreport.dll" "src\zumaerrorreport.c" "src\zumaerrorreport.def" .build\zumaerrorreport_res.o -static -luser32 -lgdi32 -lshell32 -ladvapi32 -lkernel32 -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumaerrorreport.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -Ibuilder\libwebp\include -o "bin\modules\zumawebploader.dll" "src\zumawebploader.c" "src\zumawebp_player.c" "src\zumawebploader.def" -static builder\libwebp\lib\libwebpdemux.a builder\libwebp\lib\libwebpdecoder.a -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumawebploader.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -Ibuilder\libwebp\include -o "bin\modules\zumawebpplayer.dll" "src\zumawebpplayer.c" "src\zumawebp_player.c" "src\zumawebpplayer.def" -static builder\libwebp\lib\libwebpdemux.a builder\libwebp\lib\libwebpdecoder.a -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumawebpplayer.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -o "bin\modules\zumaoverlay.dll" "src\zumaoverlay.c" "src\zumaoverlay.def" -static -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumaoverlay.dll
    if "%~1"=="" pause
    exit /b 1
)
gcc.exe -m32 -O2 -mstackrealign -s -shared -Wall -Werror=int-conversion -Isrc -Ibuilder\libwebp\include -o "bin\modules\zumatransition.dll" "src\zumatransition.c" "src\zumawebp_player.c" "src\zumatransition.def" -static builder\libwebp\lib\libwebpdecoder.a -lm -Wl,--kill-at -Wl,--enable-stdcall-fixup
if errorlevel 1 (
    echo [ERROR] Sidecar build failed: zumatransition.dll
    if "%~1"=="" pause
    exit /b 1
)

for %%M in (zumadllchecker zumawebploader zumawebpplayer zumaoverlay zumatransition zumaextrapath zumaextracolor zumacustommap zumacplxcredit zumatestingkit zumadisplay zumareshandler zumapriority zumablends zumapathattr zumaextraoption zumacolorblind zumaerrorreport) do (
    .build\zc_zdll_pack.exe pack "bin\modules\%%M.dll" ".build\packed_modules\%%M.zdll"
    if errorlevel 1 (
        echo [ERROR] Failed to pack module: %%M.dll
        if "%~1"=="" pause
        exit /b 1
    )
)
echo [OK] Sidecar modules updated and compressed (.zdll).
echo.

echo [1/4] Compiling embedded Win32 resources (res\zucompleluxe.rc)...
windres.exe -I.build -i res\zucompleluxe.rc -o .build\zucompleluxe_res.o
if errorlevel 1 (
    echo [ERROR] Resource compilation failed.
    if "%~1"=="" pause
    exit /b 1
)
echo [OK] Resources compiled: .build\zucompleluxe_res.o
echo.

echo [2/4] Compiling standalone native binary (ZuCompleluxe.exe)...
gcc.exe -O2 -s -mwindows -march=i686 -mno-sse -mno-sse2 -mstackrealign -I.build -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 ^
    src\app\zc_main.c ^
    src\app\zc_clay_ui.c ^
    src\app\zc_config.c ^
    src\app\zc_menu.c ^
    src\app\zc_update.c ^
    src\app\zc_pe_patcher.c ^
    src\app\zc_pe_core.c ^
    src\app\zc_pe_upx.c ^
    src\app\zc_x86.c ^
    src\app\zc_site_resolver.c ^
    src\app\zc_pe_stages.c ^
    src\app\zc_pe_stages_ext.c ^
    src\app\zc_pe_verifier.c ^
    src\app\zc_resource.c ^
    src\app\zc_asset_patcher.c ^
    src\app\zc_image_scaler.c ^
    .build\zucompleluxe_res.o ^
    -o "ZuCompleluxe.exe" ^
    -luser32 -lgdi32 -lcomctl32 -lshell32 -lole32 -luuid -lwininet -lz -ladvapi32 -Wl,--major-os-version=5,--minor-os-version=1,--major-subsystem-version=5,--minor-subsystem-version=1

if errorlevel 1 (
    echo [ERROR] Native application compilation failed.
    if "%~1"=="" pause
    exit /b 1
)

echo [3/4] Stamping PE TimeDateStamp and CheckSum...
.build\zc_zdll_pack.exe stamp "ZuCompleluxe.exe"
if errorlevel 1 (
    echo [ERROR] PE stamp failed.
    if "%~1"=="" pause
    exit /b 1
)

echo [4/4] Verifying generated executable...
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
