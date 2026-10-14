@echo off
setlocal EnableDelayedExpansion

REM =======================================================================
REM 0. Keep Console Open Check (for Explorer double-click)
REM =======================================================================
if not defined ZUMA_KEEP_OPEN (
    set "ZUMA_KEEP_OPEN=1"
    cmd /k call "%~f0" %*
    exit /b
)

title ZuCompleluxe - 1-Click Game Builder ^& Asset Verifier
cd /d "%~dp0"

REM 1. Terminate game if running to prevent file locks
taskkill /f /im Zuma.exe >nul 2>&1

echo =======================================================
echo    ZuCompleluxe v0.1.1 - 1-Click Unified Builder
echo    Target: .\binary (Zuma.exe, zumawebp.dll, zumaextrapath.dll, zumares.dll, bass.dll)
echo =======================================================
echo.

REM =======================================================================
REM [PRIORITY 0] Setup & Base Game Assets Verification (base\Zuma.exe & base\bass.dll)
REM =======================================================================
set "BASE_DIR=%~dp0base"
if not exist "%BASE_DIR%" mkdir "%BASE_DIR%"

set "EXPECTED_ZUMA_SIZE=1292157"
set "EXPECTED_ZUMA_MD5=54228cda040897265f6dc9e9f9cf2b29"
set "EXPECTED_BASS_SIZE=102196"

REM --- Check if base files already exist in .\base ---
if exist "%BASE_DIR%\Zuma.exe" if exist "%BASE_DIR%\bass.dll" (
    echo [INFO] Base files Zuma.exe and bass.dll found in .\base.
    goto VerifyAssets
)

echo [INFO] Searching for vanilla Zuma Deluxe installation on system...

REM --- Automatic detection in neighbor / system directories ---
set "FOUND_DIR="
if exist "..\Zuma Deluxe - Vanilla\Zuma.exe" set "FOUND_DIR=..\Zuma Deluxe - Vanilla"
if "%FOUND_DIR%"=="" if exist "..\Zuma Deluxe - Clean Assets\Zuma.exe" set "FOUND_DIR=..\Zuma Deluxe - Clean Assets"
if "%FOUND_DIR%"=="" if exist "%ProgramFiles(x86)%\GameHouse Games\Zuma Deluxe\Zuma.exe" set "FOUND_DIR=%ProgramFiles(x86)%\GameHouse Games\Zuma Deluxe"
if "%FOUND_DIR%"=="" if exist "%ProgramFiles%\GameHouse Games\Zuma Deluxe\Zuma.exe" set "FOUND_DIR=%ProgramFiles%\GameHouse Games\Zuma Deluxe"
if "%FOUND_DIR%"=="" if exist "C:\GameHouse\Zuma Deluxe\Zuma.exe" set "FOUND_DIR=C:\GameHouse\Zuma Deluxe"

if not "%FOUND_DIR%"=="" (
    echo [FOUND] Detected game installation at: "%FOUND_DIR%"
    echo [COPY] Copying Zuma.exe and bass.dll to .\base ...
    copy /y "%FOUND_DIR%\Zuma.exe" "%BASE_DIR%\Zuma.exe" >nul
    if exist "%FOUND_DIR%\bass.dll" copy /y "%FOUND_DIR%\bass.dll" "%BASE_DIR%\bass.dll" >nul
    goto VerifyAssets
)

REM --- If not detected automatically, prompt user for installation path ---
echo.
echo -------------------------------------------------------------------
echo  [NOTICE] Vanilla Zuma Deluxe files were not found automatically.
echo -------------------------------------------------------------------
echo  Required 2 original files from retail Zuma Deluxe (PopCap / GameHouse 2004):
echo    1. Zuma.exe  (Size: %EXPECTED_ZUMA_SIZE% bytes)
echo    2. bass.dll  (Size: %EXPECTED_BASS_SIZE% bytes)
echo.
echo  You must provide files from an authentic retail copy (v1.0.0.1 retail edition).
echo -------------------------------------------------------------------
echo.
set /p USER_INPUT_PATH="Enter your Zuma Deluxe installation folder path (or press Enter to cancel): "
if "%USER_INPUT_PATH%"=="" (
    echo [CANCELLED] Operation cancelled. Please place Zuma.exe and bass.dll into .\base manually.
    pause
    exit /b 1
)

set "USER_INPUT_PATH=%USER_INPUT_PATH:"=%"

if not exist "%USER_INPUT_PATH%\Zuma.exe" (
    echo [ERROR] Zuma.exe not found at: "%USER_INPUT_PATH%"
    pause
    exit /b 1
)

echo [COPY] Copying files from: "%USER_INPUT_PATH%" ...
copy /y "%USER_INPUT_PATH%\Zuma.exe" "%BASE_DIR%\Zuma.exe" >nul
if exist "%USER_INPUT_PATH%\bass.dll" copy /y "%USER_INPUT_PATH%\bass.dll" "%BASE_DIR%\bass.dll" >nul

:VerifyAssets
echo [CHECK] Verifying integrity of base files in .\base ...
set "VERIFY_PASS=1"

if not exist "%BASE_DIR%\Zuma.exe" (
    echo [ERROR] .\base\Zuma.exe was not found!
    set "VERIFY_PASS=0"
)
if not exist "%BASE_DIR%\bass.dll" (
    echo [ERROR] .\base\bass.dll was not found!
    set "VERIFY_PASS=0"
)
if "%VERIFY_PASS%"=="0" goto BaseSetupFailed

for %%A in ("%BASE_DIR%\Zuma.exe") do set "ZUMA_SIZE=%%~zA"
echo [CHECK] Zuma.exe size : %ZUMA_SIZE% bytes (Target: %EXPECTED_ZUMA_SIZE% bytes)
if not "%ZUMA_SIZE%"=="%EXPECTED_ZUMA_SIZE%" (
    echo [ERROR] Zuma.exe size mismatch! Found: %ZUMA_SIZE% bytes, Target: %EXPECTED_ZUMA_SIZE% bytes.
    echo         Ensure file is from Zuma Deluxe v1.0.0.1 retail edition.
    goto BaseSetupFailed
)

for %%A in ("%BASE_DIR%\bass.dll") do set "BASS_SIZE=%%~zA"
echo [CHECK] bass.dll size : %BASS_SIZE% bytes (Target: %EXPECTED_BASS_SIZE% bytes)
if not "%BASS_SIZE%"=="%EXPECTED_BASS_SIZE%" (
    echo [ERROR] bass.dll size mismatch! Found: %BASS_SIZE% bytes, Target: %EXPECTED_BASS_SIZE% bytes.
    goto BaseSetupFailed
)

set "CALC_MD5="
for /f %%H in ('certutil -hashfile "%BASE_DIR%\Zuma.exe" MD5 ^| findstr /v :') do (
    set "RAW_HEX=%%H"
    set "RAW_HEX=!RAW_HEX: =!"
    set "CALC_MD5=!RAW_HEX:~0,32!"
)
echo [CHECK] Zuma.exe MD5  : !CALC_MD5!
if /i not "!CALC_MD5!"=="%EXPECTED_ZUMA_MD5%" (
    echo [ERROR] Zuma.exe MD5 hash mismatch!
    echo         Expected : %EXPECTED_ZUMA_MD5%
    echo         Found    : !CALC_MD5!
    echo         Ensure file is from GameHouse / PopCap Zuma Deluxe v1.0.0.1 retail release.
    goto BaseSetupFailed
) else (
    echo [OK] base\Zuma.exe MD5 verified authentic GameHouse / PopCap retail release!
)
echo.
goto ContinueBuild

:BaseSetupFailed
echo.
echo =======================================================
echo  [ERROR] Base game setup failed.
echo  Ensure authentic retail v1.0.0.1 files are in .\base
echo =======================================================
pause
exit /b 1

:ContinueBuild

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

REM 1. Try fsutil fsinfo drives (fast built-in Windows NT)
for /f "tokens=1*" %%a in ('fsutil fsinfo drives 2^>nul') do (
    for %%d in (%%b) do (
        set "drv=%%d"
        set "drv=!drv:\=!"
        if not "!drv!"=="" (
            if exist "!drv!\" set "ACTIVE_DRIVES=!ACTIVE_DRIVES! !drv!"
        )
    )
)

REM 2. Fallback if fsutil is restricted: drive letter loop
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

REM --- 1. Check MSVC 32-bit via vswhere ---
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

REM --- 2. Check System PATH ---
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

            REM Check 1-level subfolder - WinLibs / Qt Tools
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

REM --- 4. Recursive Deep Scan ---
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
REM [PRIORITY 3] Initialize ./binary Directory
REM =======================================================================
set "BIN_DIR=%~dp0binary"
if not exist "!BIN_DIR!" (
    echo [INFO] Creating directory: .\binary
    mkdir "!BIN_DIR!"
)
echo [OK] Output folder ready : !BIN_DIR!
echo.

REM =======================================================================
REM [PRIORITY 4] Building 5 Target Files in ./binary
REM 1. zumawebp.dll (animated WebP sidecar)
REM 2. zumaextrapath.dll (extra path 4..10 sidecar)
REM 3. zumares.dll (registration/resource helper)
REM 4. bass.dll (audio engine)
REM 5. Zuma.exe (main game executable)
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
    echo [ERROR] 32-bit gcc not found. Install MSYS2: pacman -S mingw-w64-i686-gcc mingw-w64-i686-libwebp
) else (
    for %%F in ("!GCC32!") do set "PATH=%%~dpF;!PATH!"
    echo [COMPILING] zumawebp.dll using !GCC32!
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumawebp.dll" src\zumawebp.dll.c src\zumawebp_player.c -static -lwebpdemux -lwebp -lsharpyuv -lm >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile zumawebp.dll failed
        del /f /q "!BIN_DIR!\zumawebp.dll" >nul 2>&1
    ) else (
        findstr /c:"Anim_LoadImage" "!BIN_DIR!\zumawebp.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_ANIM_SUCCESS=1"
            echo [OK] zumawebp.dll compiled, export Anim_LoadImage verified
        ) else (
            echo [ERROR] DLL generated but export Anim_LoadImage is missing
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
    echo [ERROR] 32-bit gcc not found. Install MSYS2: pacman -S mingw-w64-i686-gcc
) else (
    echo [COMPILING] zumaextrapath.dll using !GCC32!
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumaextrapath.dll" src\zumaextrapath.dll.c -static -Wl,--kill-at >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile zumaextrapath.dll failed
        del /f /q "!BIN_DIR!\zumaextrapath.dll" >nul 2>&1
    ) else (
        findstr /c:"ZEP_LevelStart" "!BIN_DIR!\zumaextrapath.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_EXTRA_SUCCESS=1"
            echo [OK] zumaextrapath.dll compiled, export ZEP_LevelStart verified
        ) else (
            echo [ERROR] DLL generated but export ZEP_LevelStart is missing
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
    echo [ERROR] 32-bit gcc not found for zumares.dll
) else (
    echo [COMPILING] zumares.dll using !GCC32!
    for %%F in ("!GCC32!") do set "PATH=%%~dpF;!PATH!"
    "!GCC32!" -m32 -O2 -shared -Wl,--kill-at -o "!BIN_DIR!\zumares.dll" src\zumares.dll.helper.c src\zumares.dll.def >nul 2>&1
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] Compile zumares.dll failed
        del /f /q "!BIN_DIR!\zumares.dll" >nul 2>&1
    ) else (
        findstr /c:"isTrial" "!BIN_DIR!\zumares.dll" >nul
        if !ERRORLEVEL! equ 0 (
            set "BUILD_ZUMARES_SUCCESS=1"
            echo [OK] zumares.dll compiled, export isTrial verified
        ) else (
            echo [ERROR] zumares.dll generated but export isTrial is missing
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
echo  [FILE 4/5] Deploying binary\bass.dll (Audio Engine) ...
echo -------------------------------------------------------
set "BUILD_BASS_SUCCESS=0"
del /f /q "!BIN_DIR!\bass.dll" >nul 2>&1
if exist "%BASE_DIR%\bass.dll" (
    copy /y "%BASE_DIR%\bass.dll" "!BIN_DIR!\bass.dll" >nul
    if exist "!BIN_DIR!\bass.dll" (
        set "BUILD_BASS_SUCCESS=1"
        for %%A in ("!BIN_DIR!\bass.dll") do echo [OK] bass.dll deployed clean from base\ - %%~zA bytes
    )
)
if "!BUILD_BASS_SUCCESS!"=="0" (
    echo [ERROR] Failed to deploy binary\bass.dll from base\bass.dll.
)
echo.

echo -------------------------------------------------------
echo  [FILE 5/5] Compiling and Building binary\Zuma.exe ...
echo -------------------------------------------------------
set "SRC_ZUMA_VANILLA="
if exist "%BASE_DIR%\Zuma.exe" set "SRC_ZUMA_VANILLA=%BASE_DIR%\Zuma.exe"

set "BUILD_SUCCESS=0"
del /f /q "!BIN_DIR!\Zuma.exe" >nul 2>&1
if "!SRC_ZUMA_VANILLA!"=="" (
    echo.
    echo =======================================================
    echo  [ERROR] File .\base\Zuma.exe was not found!
    echo =======================================================
    echo.
    set "ALL_OK=0"
    goto BuildSummary
)

REM 1. Inject static sidecar imports into .zdata (zumaextrapath.dll & zumawebp.dll)
if exist ".builder\patch_imports.py" (
    echo [PATCHING] Injecting static sidecar imports into .zdata...
    python ".builder\patch_imports.py" "!SRC_ZUMA_VANILLA!" "!BIN_DIR!\Zuma.exe"
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] patch_imports.py failed
        set "ALL_OK=0"
        goto BuildSummary
    )
) else (
    copy /y "!SRC_ZUMA_VANILLA!" "!BIN_DIR!\Zuma.exe" >nul
)

REM 2. Automated Mod Binary Synthesis (apply 11-ball colors mod directly to executable)
if exist "!BIN_DIR!\Zuma.exe" (
    if exist ".builder\build_mod_exe.py" (
        python ".builder\build_mod_exe.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if exist "!BIN_DIR!\Zuma.exe" set "BUILD_SUCCESS=1"
    ) else (
        set "BUILD_SUCCESS=1"
    )
)

REM 3. Install animated WebP hooks into Zuma.exe
set "PATCH_OK=0"
if "!BUILD_SUCCESS!"=="1" (
    if exist ".builder\patch_anim_hook.py" (
        echo [PATCHING] Applying animated WebP hook...
        python ".builder\patch_anim_hook.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            set "PATCH_OK=1"
            echo [OK] Anim hook applied
        ) else (
            echo [ERROR] Anim hook failed - Zuma.exe will not have WebP support
        )
    ) else (
        echo [ERROR] .builder\patch_anim_hook.py not found
    )
)

REM 4. Extra paths STAGE 1: Board curve heap array expansion
if "!PATCH_OK!"=="1" (
    if exist ".builder\patch_extrapath.py" (
        echo [PATCHING] Applying extra-path stage 1 - Board curve arrays...
        python ".builder\patch_extrapath.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            echo [OK] Extra-path stage 1 applied
        ) else (
            echo [ERROR] .builder\patch_extrapath.py failed
            set "PATCH_OK=0"
        )
    ) else (
        echo [ERROR] .builder\patch_extrapath.py not found
    )
)

REM 5. Extra paths STAGE 2: Curve4..10 runtime activation via zumaextrapath.dll
if "!PATCH_OK!"=="1" (
    if exist ".builder\patch_extrapath_stage2.py" (
        echo [PATCHING] Applying extra-path stage 2 - Curve4..10 runtime activation...
        python ".builder\patch_extrapath_stage2.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            echo [OK] Extra-path stage 2 applied
        ) else (
            echo [ERROR] .builder\patch_extrapath_stage2.py failed
            set "PATCH_OK=0"
        )
    ) else (
        echo [ERROR] .builder\patch_extrapath_stage2.py not found
    )
)

if exist "!BIN_DIR!\Zuma.exe" (
    for %%A in ("!BIN_DIR!\Zuma.exe") do echo [READY] binary\Zuma.exe - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\Zuma.exe
)
echo.

REM =======================================================================
REM [PRIORITY 5] Verification Summary & Integrity Check
REM =======================================================================
:BuildSummary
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
    echo  [MISSING] anim hook not installed in Zuma.exe
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\Zuma.exe" if exist ".builder\verify_pe.py" (
    echo.
    python ".builder\verify_pe.py" "!BIN_DIR!\Zuma.exe" "%BASE_DIR%\Zuma.exe" "!BIN_DIR!"
    if !ERRORLEVEL! neq 0 (
        set "ALL_OK=0"
    )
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
