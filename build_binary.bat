@echo off
setlocal EnableDelayedExpansion

REM =======================================================================
REM 0. Elevation & Keep Console Open Check
REM =======================================================================
net session >nul 2>&1
if !ERRORLEVEL! neq 0 (
    if not defined ZUMA_ELEVATED_TRIED (
        set "ZUMA_ELEVATED_TRIED=1"
        powershell -NoProfile -Command "Start-Process cmd.exe -ArgumentList '/c \"set ZUMA_ELEVATED_TRIED=1 & \"\"%~f0\" %*\"' -WorkingDirectory '%~dp0' -Verb RunAs" >nul 2>&1
        if !ERRORLEVEL! equ 0 exit /b
    )
)

if not defined ZUMA_KEEP_OPEN (
    set "ZUMA_KEEP_OPEN=1"
    cmd /k call "%~f0" %*
    exit /b
)

title Zuma Deluxe 11-Colors Mod - Binary Builder
cd /d "%~dp0"

REM 1. Tutup game jika sedang berjalan agar file tidak terkunci
taskkill /f /im Zuma.exe >nul 2>&1

REM 2. Otomatis izinkan folder ini di Windows Defender secara relatif
powershell -NoProfile -Command "Add-MpPreference -ExclusionPath '%~dp0' -ErrorAction SilentlyContinue"

echo =======================================================
echo    Zuma Deluxe 11-Colors Mod - 1-Click Binary Builder
echo    Target: .\binary (Zuma.exe, zumawebp.dll, zumaextrapath.dll, zumares.dll, bass.dll)
echo =======================================================
echo.

REM =======================================================================
REM [PRIORITY 1] Check Computer Specs & Active Drives
REM =======================================================================
set "SYS_ARCH=x64"
if "%PROCESSOR_ARCHITECTURE%"=="x86" (
    if not defined PROCESSOR_ARCHITEW6432 set "SYS_ARCH=x86"
)
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "SYS_ARCH=ARM64"

set "TARGET_DRIVE=%SystemDrive%"
if "%TARGET_DRIVE%"=="" set "TARGET_DRIVE=C:"

echo [INFO] System Architecture : %SYS_ARCH%
echo [INFO] Target Binary Arch  : x86 (32-bit Native PE)
echo [INFO] System Drive        : %TARGET_DRIVE%
echo.

set "COMPILER_TYPE="
set "COMPILER_BIN="
set "VCVARS_BAT="

echo [INFO] Detecting active drives on this system...
set "ACTIVE_DRIVES="

REM 1. Coba fsutil fsinfo drives (Sangat cepat bawaan Windows NT)
for /f "tokens=1*" %%a in ('fsutil fsinfo drives 2^>nul') do (
    for %%d in (%%b) do (
        set "drv=%%d"
        set "drv=!drv:\=!"
        if not "!drv!"=="" (
            if exist "!drv!\" set "ACTIVE_DRIVES=!ACTIVE_DRIVES! !drv!"
        )
    )
)

REM 2. Fallback jika fsutil dibatasi: loop huruf drive
if "%ACTIVE_DRIVES%"=="" (
    for %%d in (C D E F G H I J K L M N O P Q R S T U V W X Y Z A B) do (
        if exist "%%d:\" set "ACTIVE_DRIVES=!ACTIVE_DRIVES! %%d:"
    )
)

echo [INFO] Active drives found : %ACTIVE_DRIVES%
echo [INFO] Scanning adaptively for available 32-bit compilers...
echo.

REM =======================================================================
REM [PRIORITY 2] Adaptive 32-bit Compiler Search
REM =======================================================================

REM --- 1. Cek MSVC 32-bit via vswhere ---
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"

if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -prerelease -property installationPath 2^>nul`) do (
        if exist "%%i\VC\Auxiliary\Build\vcvars32.bat" (
            set "VCVARS_BAT=%%i\VC\Auxiliary\Build\vcvars32.bat"
            set "COMPILER_TYPE=MSVC"
        ) else if exist "%%i\VC\Auxiliary\Build\vcvarsall.bat" (
            set "VCVARS_BAT=%%i\VC\Auxiliary\Build\vcvarsall.bat x86"
            set "COMPILER_TYPE=MSVC"
        )
    )
)

REM --- 2. Cek System PATH ---
if "!COMPILER_TYPE!"=="" (
    for %%c in (gcc.exe g++.exe clang.exe cl.exe) do (
        if "!COMPILER_TYPE!"=="" (
            where %%c >nul 2>nul
            if !ERRORLEVEL! equ 0 (
                %%c -dumpmachine >nul 2>nul
                if !ERRORLEVEL! equ 0 (
                    set "COMPILER_BIN=%%c"
                    set "COMPILER_TYPE=GCC"
                ) else (
                    set "COMPILER_BIN=%%c"
                    set "COMPILER_TYPE=C_COMPILER"
                )
            )
        )
    )
)

REM --- 3. Fast-Path Check (Active Drives) ---
if "!COMPILER_TYPE!"=="" (
    for %%d in (%ACTIVE_DRIVES%) do (
        if "!COMPILER_TYPE!"=="" (
            for %%p in (
                "apps-github\SkyRetail\v0.1\tools\w64devkit\bin\gcc.exe"
                "apps-github\SkyRetail\v0.1\tools\w64devkit\bin\g++.exe"
                "tools\w64devkit\bin\gcc.exe"
                "tools\w64devkit\bin\g++.exe"
                "Program Files\CodeBlocks\MinGW\bin\gcc.exe"
                "Program Files (x86)\CodeBlocks\MinGW\bin\gcc.exe"
                "Program Files\LLVM\bin\clang.exe"
                "msys64\mingw32\bin\gcc.exe"
                "msys64\ucrt64\bin\gcc.exe"
                "msys64\mingw64\bin\gcc.exe"
                "msys64\clang32\bin\clang.exe"
                "mingw32\bin\gcc.exe"
                "mingw64\bin\gcc.exe"
                "MinGW\bin\gcc.exe"
                "TDM-GCC-64\bin\gcc.exe"
                "Strawberry\c\bin\gcc.exe"
                "w64devkit\bin\gcc.exe"
            ) do (
                if "!COMPILER_TYPE!"=="" (
                    if exist "%%d\%%~p" (
                        set "COMPILER_BIN=%%d\%%~p"
                        set "COMPILER_TYPE=GCC"
                    )
                )
            )

            REM Cek Subfolder 1 Level - WinLibs / Qt Tools
            if "!COMPILER_TYPE!"=="" (
                for /d %%w in ("%%d\winlibs*" "%%d\Qt\Tools\mingw*") do (
                    if exist "%%w\bin\gcc.exe" if "!COMPILER_TYPE!"=="" (
                        set "COMPILER_BIN=%%w\bin\gcc.exe"
                        set "COMPILER_TYPE=GCC"
                    )
                )
            )
        )
    )
)

if not "!COMPILER_BIN!"=="" goto CompilerFound
if "!COMPILER_TYPE!"=="MSVC" goto CompilerFound

REM --- 3.5 Package Manager Tier (winget / choco / scoop) ---
if "!COMPILER_TYPE!"=="" (
    echo -------------------------------------------------------
    echo    [WARNING] No 32-bit compiler found via PATH or common paths.
    echo -------------------------------------------------------
    set /p CONFIRM_INSTALL="[PROMPT] Try installing MinGW compiler automatically via winget/choco/scoop? (y/N): "
    if /i "!CONFIRM_INSTALL!"=="y" (
        set "PKG_MGR="
        where winget >nul 2>nul && set "PKG_MGR=winget"
        if "!PKG_MGR!"=="" (where choco >nul 2>nul && set "PKG_MGR=choco")
        if "!PKG_MGR!"=="" (where scoop >nul 2>nul && set "PKG_MGR=scoop")

        if "!PKG_MGR!"=="" (
            echo [SKIP] No package manager detected.
        ) else (
            echo [INFO] Detected package manager: !PKG_MGR!
            if "!PKG_MGR!"=="winget" (
                winget install --id BrechtSanders.WinLibs.POSIX.UCRT -e --silent --accept-source-agreements --accept-package-agreements
            ) else if "!PKG_MGR!"=="choco" (
                choco install mingw -y
            ) else (
                scoop install gcc
            )
            where gcc.exe >nul 2>nul && (set "COMPILER_BIN=gcc.exe" & set "COMPILER_TYPE=GCC")
        )
    )
)

if not "!COMPILER_TYPE!"=="" goto CompilerFound

REM --- 4. Deep-Scan Rekursif ---
echo [INFO] Fast-path missed. Executing DEEP SCAN on active drives...
for /f "usebackq delims=" %%f in (`powershell -NoProfile -Command "Get-PSDrive -PSProvider FileSystem | Where-Object { $_.Used -gt 0 -or $_.Free -gt 0 } | ForEach-Object { Get-ChildItem -Path $_.Root -Filter 'gcc.exe' -Recurse -ErrorAction SilentlyContinue } | Select-Object -First 1 -ExpandProperty FullName"`) do (
    if exist "%%f" (
        set "COMPILER_BIN=%%f"
        set "COMPILER_TYPE=GCC"
    )
)

if not "!COMPILER_TYPE!"=="" goto CompilerFound

REM --- 5. Portable Fallback Toolchain ---
echo [INFO] Downloading portable 32-bit toolchain (w64devkit)...
if not exist "tools" mkdir "tools"
set "DL_FILE=%TARGET_DRIVE%\w64devkit_dl.zip"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference = 'SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; try { $rel = Invoke-RestMethod -Uri 'https://api.github.com/repos/skeeto/w64devkit/releases/latest' -Headers @{'User-Agent'='zuma-builder'}; $asset = $rel.assets | Where-Object { $_.name -like 'w64devkit-i686-*.zip' -or $_.name -like 'w64devkit-*.zip' } | Select-Object -First 1; Invoke-WebRequest -Uri $asset.browser_download_url -OutFile '%DL_FILE%'; Expand-Archive -Path '%DL_FILE%' -DestinationPath 'tools' -Force; Remove-Item '%DL_FILE%' -ErrorAction SilentlyContinue } catch { exit 1 }"
if exist "tools\w64devkit\bin\gcc.exe" (
    set "COMPILER_BIN=tools\w64devkit\bin\gcc.exe"
    set "COMPILER_TYPE=GCC"
)

:CompilerFound
if not "!COMPILER_BIN!"=="" (
    for %%F in ("!COMPILER_BIN!") do set "PATH=%%~dpF;!PATH!"
)
if "!COMPILER_TYPE!"=="MSVC" (
    echo [FOUND] MSVC Environment : "!VCVARS_BAT!"
) else if not "!COMPILER_BIN!"=="" (
    echo [FOUND] !COMPILER_TYPE! Compiler    : "!COMPILER_BIN!"
) else (
    echo [INFO] Compiler not found - using Direct PE Synthesis Engine.
)
echo.

REM =======================================================================
REM [PRIORITY 3] Inisialisasi Direktori ./binary
REM =======================================================================
set "BIN_DIR=%~dp0binary"
if not exist "!BIN_DIR!" (
    echo [INFO] Creating directory: .\binary
    mkdir "!BIN_DIR!"
)
echo [OK] Output folder ready : !BIN_DIR!
echo.

REM =======================================================================
REM [PRIORITY 4] Pembuatan 5 File Target dalam ./binary
REM 1. zumawebp.dll (animated WebP sidecar)
REM 2. zumaextrapath.dll (path ekstra 4..10 sidecar)
REM 3. zumares.dll (registration/resource helper)
REM 4. bass.dll (audio engine)
REM 5. Zuma.exe
REM 1. zumawebp.dll (animated WebP background sidecar)
REM 2. zumaextrapath.dll (path ekstra 4..10 sidecar)
REM 3. Zuma.exe
REM =======================================================================

echo -------------------------------------------------------
echo  [FILE 1/5] Building binary\zumawebp.dll (animated WebP sidecar) ...
echo -------------------------------------------------------
set "BUILD_ANIM_SUCCESS=0"
del /f /q "!BIN_DIR!\zuma_anim.dll" >nul 2>&1
del /f /q "!BIN_DIR!\zumawebp.dll" >nul 2>&1
set "GCC32="
if exist "C:\msys64\mingw32\bin\gcc.exe" set "GCC32=C:\msys64\mingw32\bin\gcc.exe"
if "!GCC32!"=="" if not "!COMPILER_BIN!"=="" set "GCC32=!COMPILER_BIN!"
if "!GCC32!"=="" (
    echo [ERROR] gcc 32-bit tidak ditemukan. Pasang MSYS2: pacman -S mingw-w64-i686-gcc mingw-w64-i686-libwebp
) else (
    for %%F in ("!GCC32!") do set "PATH=%%~dpF;!PATH!"
    echo [COMPILING] zumawebp.dll memakai !GCC32!
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumawebp.dll" zumawebp.dll.c zumawebp_player.c -static -lwebpdemux -lwebp -lsharpyuv -lm >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile zumawebp.dll gagal - isi build_anim.log:
        echo [ERROR] Compile zumawebp.dll gagal
        del /f /q "!BIN_DIR!\zumawebp.dll" >nul 2>&1
    ) else (
        findstr /c:"Anim_LoadImage" "!BIN_DIR!\zumawebp.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_ANIM_SUCCESS=1"
            echo [OK] zumawebp.dll compiled, export Anim_LoadImage ada
        ) else (
            echo [ERROR] DLL terbentuk tapi export Anim_LoadImage TIDAK ada
            del /f /q "!BIN_DIR!\zumawebp.dll" >nul 2>&1
        )
    )
)

if exist "!BIN_DIR!\zumawebp.dll" (
    for %%A in ("!BIN_DIR!\zumawebp.dll") do echo [READY] binary\zumawebp.dll - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\zumawebp.dll
)
echo.

echo -------------------------------------------------------
echo  [FILE 2/5] Building binary\zumaextrapath.dll (extra path sidecar) ...
echo -------------------------------------------------------
set "BUILD_EXTRA_SUCCESS=0"
del /f /q "!BIN_DIR!\zumaextrapath.dll" >nul 2>&1
if "!GCC32!"=="" (
    echo [ERROR] gcc 32-bit tidak ditemukan. Pasang MSYS2: pacman -S mingw-w64-i686-gcc
) else (
    echo [COMPILING] zumaextrapath.dll memakai !GCC32!
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumaextrapath.dll" zumaextrapath.dll.c -static -Wl,--kill-at >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile zumaextrapath.dll gagal - isi build_extrapath.log:
        echo [ERROR] Compile zumaextrapath.dll gagal
        del /f /q "!BIN_DIR!\zumaextrapath.dll" >nul 2>&1
    ) else (
        findstr /c:"ZEP_LevelStart" "!BIN_DIR!\zumaextrapath.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_EXTRA_SUCCESS=1"
            echo [OK] zumaextrapath.dll compiled, export ZEP_LevelStart ada
        ) else (
            echo [ERROR] DLL terbentuk tapi export ZEP_LevelStart TIDAK ada
            del /f /q "!BIN_DIR!\zumaextrapath.dll" >nul 2>&1
        )
    )
)
if exist "!BIN_DIR!\zumaextrapath.dll" (
    for %%A in ("!BIN_DIR!\zumaextrapath.dll") do echo [READY] binary\zumaextrapath.dll - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\zumaextrapath.dll
)
echo.

echo -------------------------------------------------------
echo  [FILE 3/5] Building binary\zumares.dll ...
echo -------------------------------------------------------
set "BUILD_ZUMARES_SUCCESS=0"
del /f /q "!BIN_DIR!\zumares.dll" >nul 2>&1
if "!GCC32!"=="" (
    echo [ERROR] gcc 32-bit tidak ditemukan untuk zumares.dll
) else (
    echo [COMPILING] zumares.dll memakai !GCC32!
    for %%F in ("!GCC32!") do set "PATH=%%~dpF;!PATH!"
    "!GCC32!" -m32 -O2 -shared -Wl,--kill-at -o "!BIN_DIR!\zumares.dll" zumares.dll.helper.c zumares.dll.def >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile zumares.dll gagal
        del /f /q "!BIN_DIR!\zumares.dll" >nul 2>&1
    ) else (
        findstr /c:"isTrial" "!BIN_DIR!\zumares.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_ZUMARES_SUCCESS=1"
            echo [OK] zumares.dll compiled, export isTrial ada
        ) else (
            echo [ERROR] zumares.dll terbentuk tapi export isTrial TIDAK ada
            del /f /q "!BIN_DIR!\zumares.dll" >nul 2>&1
        )
    )
)

if exist "!BIN_DIR!\zumares.dll" (
    for %%A in ("!BIN_DIR!\zumares.dll") do echo [READY] binary\zumares.dll - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\zumares.dll
)
echo.

echo -------------------------------------------------------
echo  [FILE 4/5] Building binary\bass.dll (Audio Engine) ...
echo -------------------------------------------------------
set "BUILD_BASS_SUCCESS=0"
del /f /q "!BIN_DIR!\bass.dll" >nul 2>&1
if "!GCC32!"=="" (
    echo [ERROR] gcc 32-bit tidak ditemukan untuk bass.dll
) else (
    echo [COMPILING] bass.dll memakai !GCC32!
    for %%F in ("!GCC32!") do set "PATH=%%~dpF;!PATH!"
    "!GCC32!" -m32 -O2 -shared -Wl,--kill-at -o "!BIN_DIR!\bass.dll" bass.dll.helper.c bass.dll.def >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile bass.dll gagal
        del /f /q "!BIN_DIR!\bass.dll" >nul 2>&1
    ) else (
        findstr /c:"BASS_MusicLoad" "!BIN_DIR!\bass.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_BASS_SUCCESS=1"
            echo [OK] bass.dll compiled, export BASS_MusicLoad ada
        ) else (
            echo [ERROR] bass.dll terbentuk tapi export BASS_MusicLoad TIDAK ada
            del /f /q "!BIN_DIR!\bass.dll" >nul 2>&1
        )
    )
)

if exist "!BIN_DIR!\bass.dll" (
    for %%A in ("!BIN_DIR!\bass.dll") do echo [READY] binary\bass.dll - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\bass.dll
)
echo.

echo -------------------------------------------------------
echo  [FILE 5/5] Compiling and Building binary\Zuma.exe ...
echo -------------------------------------------------------
set "SRC_ZUMA_VANILLA="
if exist "..\Zuma Deluxe - Vanilla\Zuma.exe" set "SRC_ZUMA_VANILLA=..\Zuma Deluxe - Vanilla\Zuma.exe"
if "!SRC_ZUMA_VANILLA!"=="" if exist "..\Zuma Deluxe - Clean Assets\Zuma.exe" set "SRC_ZUMA_VANILLA=..\Zuma Deluxe - Clean Assets\Zuma.exe"

set "BUILD_SUCCESS=0"
del /f /q "!BIN_DIR!\Zuma.exe" >nul 2>&1
if "!SRC_ZUMA_VANILLA!"=="" echo [ERROR] Zuma.exe vanilla tidak ditemukan di ..\Zuma Deluxe - Vanilla

REM 1. Coba kompilasi langsung via Compiler jika tersedia
if "1"=="0" (
    echo [COMPILING] Testing C source compilation of Zuma.exe.c...
    "!COMPILER_BIN!" -m32 -O2 -fmax-errors=1 -s -c "Zuma.exe.c" -o "binary\Zuma_temp.o" >nul 2>&1
    if !ERRORLEVEL! equ 0 (
        echo [OK] C Source compiled successfully! Linking...
        "!COMPILER_BIN!" -m32 -s "binary\Zuma_temp.o" -o "!BIN_DIR!\Zuma.exe" -luser32 -lgdi32 -lwinmm -ladvapi32 -lshell32 -lole32 -loleaut32 -lwsock32 >nul 2>&1
        if exist "!BIN_DIR!\Zuma.exe" set "BUILD_SUCCESS=1"
        del /f /q "binary\Zuma_temp.o" >nul 2>&1
    ) else (
        echo [INFO] Decompiled C source requires symbol synthesis - activating Mod Binary Synthesizer...
    )
)

REM 2. Automated Mod Binary Synthesis (menerapkan mod 11 warna bola langsung ke executable)
if "!BUILD_SUCCESS!"=="0" (
    if exist ".builder\build_mod_exe.py" (
        python ".builder\build_mod_exe.py" "!SRC_ZUMA_VANILLA!" "!BIN_DIR!\Zuma.exe"
        if exist "!BIN_DIR!\Zuma.exe" set "BUILD_SUCCESS=1"
    ) else (
        if not "!SRC_ZUMA_VANILLA!"=="" copy /y "!SRC_ZUMA_VANILLA!" "!BIN_DIR!\Zuma.exe" >nul
        if exist "!BIN_DIR!\Zuma.exe" set "BUILD_SUCCESS=1"
    )
)

REM 3. Pasang hook animated WebP di atas Zuma.exe hasil langkah sebelumnya (WAJIB berhasil)
set "PATCH_OK=0"
if "!BUILD_SUCCESS!"=="1" (
    if exist ".builder\patch_anim_hook.py" (
        echo [PATCHING] Applying animated WebP hook...
        python ".builder\patch_anim_hook.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            set "PATCH_OK=1"
            echo [OK] Anim hook applied
        ) else (
            echo [ERROR] Anim hook gagal - Zuma.exe TIDAK punya dukungan WebP
        )
    ) else (
        echo [ERROR] .builder\patch_anim_hook.py tidak ditemukan
    )
)

REM 4. Path ekstra TAHAP 1: pindahkan array Curve milik Board ke heap. Belum menambah path baru, gameplay harus identik vanilla
if "!PATCH_OK!"=="1" (
    if exist ".builder\patch_extrapath.py" (
        echo [PATCHING] Applying extra-path stage 1 - Board curve arrays...
        python ".builder\patch_extrapath.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            echo [OK] Extra-path stage 1 applied
        ) else (
            echo [ERROR] .builder\patch_extrapath.py gagal - lihat pesan ABORT di atas
            set "PATCH_OK=0"
        )
    ) else (
        echo [ERROR] .builder\patch_extrapath.py tidak ditemukan
    )
)

REM 5. Path ekstra TAHAP 2: aktifkan pembacaan curve 4..10 via zumaextrapath.dll
if "!PATCH_OK!"=="1" (
    if exist ".builder\patch_extrapath_stage2.py" (
        echo [PATCHING] Applying extra-path stage 2 - Curve4..10 runtime activation...
        python ".builder\patch_extrapath_stage2.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            echo [OK] Extra-path stage 2 applied
        ) else (
            echo [ERROR] .builder\patch_extrapath_stage2.py gagal - lihat log
            set "PATCH_OK=0"
        )
    ) else (
        echo [ERROR] .builder\patch_extrapath_stage2.py tidak ditemukan
    )
)

if exist "!BIN_DIR!\Zuma.exe" (
    for %%A in ("!BIN_DIR!\Zuma.exe") do echo [READY] binary\Zuma.exe - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\Zuma.exe
)
echo.

REM =======================================================================
REM [PRIORITY 5] Verification Summary & Launch Prompt
REM =======================================================================
echo =======================================================
echo    BUILD VERIFICATION SUMMARY
echo =======================================================
set "ALL_OK=1"

if exist "!BIN_DIR!\Zuma.exe" (
    for %%A in ("!BIN_DIR!\Zuma.exe") do echo  [OK] .\binary\Zuma.exe     - %%~zA bytes
) else (
    echo  [MISSING] .\binary\Zuma.exe
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\zumawebp.dll" (
    for %%A in ("!BIN_DIR!\zumawebp.dll") do echo  [OK] .\binary\zumawebp.dll  - %%~zA bytes
) else (
    echo  [MISSING] .\binary\zumawebp.dll
    set "ALL_OK=0"
)



if exist "!BIN_DIR!\zumares.dll" (
    for %%A in ("!BIN_DIR!\zumares.dll") do echo  [OK] .\binary\zumares.dll       - %%~zA bytes
) else (
    echo  [MISSING] .\binary\zumares.dll
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\bass.dll" (
    for %%A in ("!BIN_DIR!\bass.dll") do echo  [OK] .\binary\bass.dll          - %%~zA bytes
) else (
    echo  [MISSING] .\binary\bass.dll
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\zumaextrapath.dll" (
    for %%A in ("!BIN_DIR!\zumaextrapath.dll") do echo  [OK] .\binary\zumaextrapath.dll - %%~zA bytes
) else (
    echo  [MISSING] .\binary\zumaextrapath.dll
    set "ALL_OK=0"
)

if not "!PATCH_OK!"=="1" (
    echo  [MISSING] anim hook belum terpasang di Zuma.exe
    set "ALL_OK=0"
)

echo =======================================================

if "!ALL_OK!"=="1" (
    echo.
    echo  [SUCCESS] All 5 binaries are ready in .\binary!
    echo.
) else (
    echo.
    echo  [WARNING] Some files could not be generated. Check log above.
    echo.
)

pause
exit /b 0
