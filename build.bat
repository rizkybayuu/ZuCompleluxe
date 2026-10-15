@echo off
setlocal EnableDelayedExpansion

REM =======================================================================
REM 0. Check non-interactive / CI flag
REM =======================================================================
set "NON_INTERACTIVE=0"
for %%a in (%*) do (
    if /i "%%a"=="/yes" set "NON_INTERACTIVE=1"
    if /i "%%a"=="-y" set "NON_INTERACTIVE=1"
    if /i "%%a"=="/y" set "NON_INTERACTIVE=1"
)
if defined CI set "NON_INTERACTIVE=1"
if "!NON_INTERACTIVE!"=="1" set "ZUMA_KEEP_OPEN=1"

REM =======================================================================
REM 0.1 Keep Console Open Check (for Explorer double-click only)
REM =======================================================================
if not defined ZUMA_KEEP_OPEN (
    set "ZUMA_KEEP_OPEN=1"
    cmd /k call "%~f0" %*
    exit /b
)

REM 1. Terminate game if running to prevent file locks
taskkill /f /im Zuma.exe >nul 2>&1

echo =======================================================
echo    ZuCompleluxe v0.3.0.1 - 1-Click Unified Builder
echo    Target: .\binary (Zuma.exe, zumawebp.dll, zumaextrapath.dll, zumaextracolor.dll)
echo =======================================================
echo.

REM =======================================================================
REM [PRIORITY 0] Setup & Base Game Asset Verification (.\base\Zuma.exe)
REM =======================================================================
set "BASE_DIR=base"
set "BIN_DIR=binary"
if not exist "%BASE_DIR%" mkdir "%BASE_DIR%"

set "EXPECTED_ZUMA_SIZE=1292157"
set "EXPECTED_ZUMA_MD5=54228cda040897265f6dc9e9f9cf2b29"

REM --- Check if base Zuma.exe already exists in .\base ---
if exist "%BASE_DIR%\Zuma.exe" (
    echo [INFO] Found .\base\Zuma.exe.
    goto VerifyAssets
)

echo.
echo ===================================================================
echo  [PREREQUISITE NOTICE]
echo  This builder requires an authentic retail copy of Zuma Deluxe (v1.0.0.1).
echo.
echo  Please place your original 'Zuma.exe' into the 'base' folder:
echo    Target Path : .\base\Zuma.exe
echo    Target Size : %EXPECTED_ZUMA_SIZE% bytes
echo    Target MD5  : %EXPECTED_ZUMA_MD5%
echo.
echo  (Note: bass.dll and zumares.dll are untouched vanilla commercial files
echo   and do NOT need to be in .\base or .\binary. They remain in your game folder.)
echo ===================================================================
echo.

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
    echo [COPY] Copying Zuma.exe to .\base ...
    copy /y "%FOUND_DIR%\Zuma.exe" "%BASE_DIR%\Zuma.exe" >nul
    goto VerifyAssets
)

REM --- If not detected automatically, prompt user for installation path ---
echo [PROMPT] Enter your Zuma Deluxe installation folder path (or press Enter to cancel):
set /p USER_INPUT_PATH="> "
if "%USER_INPUT_PATH%"=="" (
    echo [CANCELLED] Operation cancelled. Please place Zuma.exe into .\base\Zuma.exe manually.
    pause
    exit /b 1
)

set "USER_INPUT_PATH=%USER_INPUT_PATH:"=%"

if not exist "%USER_INPUT_PATH%\Zuma.exe" (
    echo [ERROR] Zuma.exe not found at: "%USER_INPUT_PATH%"
    pause
    exit /b 1
)

echo [COPY] Copying Zuma.exe from: "%USER_INPUT_PATH%" ...
copy /y "%USER_INPUT_PATH%\Zuma.exe" "%BASE_DIR%\Zuma.exe" >nul

:VerifyAssets
echo [CHECK] Verifying integrity of base files in .\base ...
set "VERIFY_PASS=1"

if not exist "%BASE_DIR%\Zuma.exe" (
    echo [ERROR] .\base\Zuma.exe was not found!
    set "VERIFY_PASS=0"
    goto BaseSetupFailed
)

for %%A in ("%BASE_DIR%\Zuma.exe") do set "ZUMA_SIZE=%%~zA"
echo [CHECK] Zuma.exe size : %ZUMA_SIZE% bytes (Target: %EXPECTED_ZUMA_SIZE% bytes)
if not "%ZUMA_SIZE%"=="%EXPECTED_ZUMA_SIZE%" (
    echo [ERROR] Zuma.exe size mismatch! Found: %ZUMA_SIZE% bytes, Target: %EXPECTED_ZUMA_SIZE% bytes.
    echo         Ensure file is from Zuma Deluxe v1.0.0.1 retail edition.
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
REM [PRIORITY 2.5] Adaptive Python Environment Detection & Setup
REM =======================================================================
echo [INFO] Scanning adaptively for available Python 3.8+ runtime...
set "PYTHON_BIN="

REM --- 1. Check local tools\python\python.exe first ---
if exist "tools\python\python.exe" (
    "tools\python\python.exe" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
    if !ERRORLEVEL! equ 0 (
        set "PYTHON_BIN=tools\python\python.exe"
    )
)

REM --- 2. Check System PATH (python.exe or py.exe), filtering WindowsApps stubs ---
if "!PYTHON_BIN!"=="" (
    for /f "delims=" %%p in ('where python.exe py.exe 2^>nul') do (
        if "!PYTHON_BIN!"=="" (
            echo "%%p" | findstr /i "WindowsApps" >nul
            if !ERRORLEVEL! neq 0 (
                "%%p" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
                if !ERRORLEVEL! equ 0 (
                    set "PYTHON_BIN=%%p"
                )
            )
        )
    )
)

REM --- 3. Fast-Path Check on Active Drives & Common Directories ---
if "!PYTHON_BIN!"=="" (
    for %%d in (%ACTIVE_DRIVES%) do (
        if "!PYTHON_BIN!"=="" (
            for %%p in (
                "Python314\python.exe"
                "Python313\python.exe"
                "Python312\python.exe"
                "Python311\python.exe"
                "Python310\python.exe"
                "Python39\python.exe"
                "Python38\python.exe"
                "Program Files\Python314\python.exe"
                "Program Files\Python313\python.exe"
                "Program Files\Python312\python.exe"
                "Program Files\Python311\python.exe"
                "Program Files\Python310\python.exe"
                "Program Files\Python39\python.exe"
                "Program Files\Python38\python.exe"
            ) do (
                if "!PYTHON_BIN!"=="" (
                    if exist "%%d\%%~p" (
                        "%%d\%%~p" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
                        if !ERRORLEVEL! equ 0 (
                            set "PYTHON_BIN=%%d\%%~p"
                        )
                    )
                )
            )

            REM Check LocalAppData Programs Python
            if "!PYTHON_BIN!"=="" (
                if exist "%LocalAppData%\Programs\Python" (
                    for /d %%w in ("%LocalAppData%\Programs\Python\Python3*") do (
                        if "!PYTHON_BIN!"=="" (
                            if exist "%%w\python.exe" (
                                "%%w\python.exe" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
                                if !ERRORLEVEL! equ 0 (
                                    set "PYTHON_BIN=%%w\python.exe"
                                )
                            )
                        )
                    )
                )
            )
        )
    )
)

if not "!PYTHON_BIN!"=="" goto PythonFound

REM --- 4. Package Manager Auto-Installation (winget / choco / scoop) ---
set "PKG_MGR="
where winget >nul 2>nul && set "PKG_MGR=winget"
if "!PKG_MGR!"=="" (where choco >nul 2>nul && set "PKG_MGR=choco")
if "!PKG_MGR!"=="" (where scoop >nul 2>nul && set "PKG_MGR=scoop")

if not "!PKG_MGR!"=="" (
    echo -------------------------------------------------------
    echo    [WARNING] Python 3.8+ was not found on your system.
    echo -------------------------------------------------------
    set "CONFIRM_PY=y"
    if "!NON_INTERACTIVE!"=="0" (
        set /p CONFIRM_PY="[PROMPT] Try installing Python automatically via !PKG_MGR!? (Y/n): "
    )
    if not "!CONFIRM_PY!"=="n" if not "!CONFIRM_PY!"=="N" (
        echo [INFO] Installing Python via !PKG_MGR! ...
        if "!PKG_MGR!"=="winget" (
            winget install --id Python.Python.3.11 -e --silent --accept-source-agreements --accept-package-agreements
        ) else if "!PKG_MGR!"=="choco" (
            choco install python -y
        ) else (
            scoop install python
        )

        REM Rescan after package manager install
        for /f "delims=" %%p in ('where python.exe py.exe 2^>nul') do (
            if "!PYTHON_BIN!"=="" (
                echo "%%p" | findstr /i "WindowsApps" >nul
                if !ERRORLEVEL! neq 0 (
                    "%%p" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
                    if !ERRORLEVEL! equ 0 (
                        set "PYTHON_BIN=%%p"
                    )
                )
            )
        )
        if "!PYTHON_BIN!"=="" if exist "%LocalAppData%\Programs\Python" (
            for /d %%w in ("%LocalAppData%\Programs\Python\Python3*") do (
                if "!PYTHON_BIN!"=="" if exist "%%w\python.exe" (
                    "%%w\python.exe" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
                    if !ERRORLEVEL! equ 0 set "PYTHON_BIN=%%w\python.exe"
                )
            )
        )
    )
)

if not "!PYTHON_BIN!"=="" goto PythonFound

REM --- 5. Portable Embedded Python Fallback Download ---
echo [INFO] Downloading portable embedded Python 3.11 (zero-dependency fallback)...
if not exist "tools\python" mkdir "tools\python"
set "PY_ZIP=%TEMP%\python_embed_%RANDOM%.zip"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference = 'SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; $url = 'https://www.python.org/ftp/python/3.11.9/python-3.11.9-embed-win32.zip'; $outFile = '%PY_ZIP%'; $dest = 'tools\python'; $success = $false; for ($i=0; $i -lt 3; $i++) { try { Invoke-WebRequest -Uri $url -OutFile $outFile -TimeoutSec 30; if (Test-Path $outFile) { Expand-Archive -Path $outFile -DestinationPath $dest -Force; $success = $true; break } } catch { Start-Sleep -Seconds 2 } } Remove-Item $outFile -Force -ErrorAction SilentlyContinue; if (-not $success -or -not (Test-Path 'tools\python\python.exe')) { exit 1 }"

if exist "tools\python\python.exe" (
    "tools\python\python.exe" -c "import sys; assert sys.version_info >= (3, 8)" >nul 2>&1
    if !ERRORLEVEL! equ 0 (
        set "PYTHON_BIN=tools\python\python.exe"
    )
)

if "!PYTHON_BIN!"=="" (
    if exist "tools\python" rmdir /s /q "tools\python" >nul 2>&1
)

:PythonFound
if "!PYTHON_BIN!"=="" goto PythonNotFound

echo "!PYTHON_BIN!" | findstr /c:"\\" >nul
if !ERRORLEVEL! equ 0 (
    for %%F in ("!PYTHON_BIN!") do set "PATH=%%~dpF;!PATH!"
)
set "PY_VER_STR=unknown"
for /f "tokens=*" %%V in ('"!PYTHON_BIN!" --version 2^>^&1') do set "PY_VER_STR=%%V"
echo [FOUND] Python Runtime    : "!PYTHON_BIN!" - !PY_VER_STR!
goto PythonReady

:PythonNotFound
echo [ERROR] Python 3.8+ could not be located or installed.
echo         Please install Python manually from https://www.python.org/
pause
exit /b 1

:PythonReady
echo.

REM =======================================================================
REM [PRIORITY 3] Initialize .\binary Directory
REM =======================================================================
set "BIN_DIR=binary"
if not exist "!BIN_DIR!" (
    echo [INFO] Creating directory: .\binary
    mkdir "!BIN_DIR!"
)
echo [OK] Output folder ready : !BIN_DIR!
echo.

REM =======================================================================
REM [PRIORITY 4] Building 4 Target Mod Files in .\binary
REM 1. zumawebp.dll (animated WebP sidecar)
REM 2. zumaextrapath.dll (extra path 4..10 sidecar)
REM 3. zumaextracolor.dll (11-ball color sidecar)
REM 4. Zuma.exe (patched game executable)
REM =======================================================================

REM Clean up any old files in .\binary
del /f /q "!BIN_DIR!\zumares.dll" >nul 2>&1
del /f /q "!BIN_DIR!\bass.dll" >nul 2>&1

echo -------------------------------------------------------
echo  [FILE 1/4] Building binary\zumawebp.dll (animated WebP sidecar) ...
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
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumawebp.dll" src\zumawebp.dll.c src\zumawebp_player.c -static -lwebpdemux -lwebp -lsharpyuv -lm -Wl,--no-insert-timestamp >nul 2>&1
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
echo  [FILE 2/4] Building binary\zumaextrapath.dll (extra path sidecar) ...
echo -------------------------------------------------------
set "BUILD_EXTRA_SUCCESS=0"
del /f /q "!BIN_DIR!\zumaextrapath.dll" >nul 2>&1
if "!GCC32!"=="" (
    echo [ERROR] 32-bit gcc not found. Install MSYS2: pacman -S mingw-w64-i686-gcc
) else (
    echo [COMPILING] zumaextrapath.dll using !GCC32!
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumaextrapath.dll" src\zumaextrapath.dll.c -static -Wl,--kill-at -Wl,--no-insert-timestamp >nul 2>&1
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
echo  [FILE 3/4] Building binary\zumaextracolor.dll (11-color sidecar) ...
echo -------------------------------------------------------
set "BUILD_COLOR_SUCCESS=0"
del /f /q "!BIN_DIR!\zumaextracolor.dll" >nul 2>&1
if not "!GCC32!"=="" (
    echo [COMPILING] zumaextracolor.dll using !GCC32!
    for %%F in ("!GCC32!") do set "PATH=%%~dpF;!PATH!"
    "!GCC32!" -m32 -O2 -s -shared -o "!BIN_DIR!\zumaextracolor.dll" src\zumaextracolor.dll.c -static -Wl,--kill-at -Wl,--no-insert-timestamp >nul 2>&1
) else (
    echo [COMPILING] zumaextracolor.dll using zig cc
    "!PYTHON_BIN!" -m ziglang cc -target x86-windows-gnu -O2 -shared -o "!BIN_DIR!\zumaextracolor.dll" src\zumaextracolor.dll.c >nul 2>&1
)
if exist "!BIN_DIR!\zumaextracolor.dll" (
    findstr /c:"ZEC_ExtractAll" "!BIN_DIR!\zumaextracolor.dll" >nul
    if !ERRORLEVEL! equ 0 (
        set "BUILD_COLOR_SUCCESS=1"
        echo [OK] zumaextracolor.dll compiled, export ZEC_ExtractAll verified
    ) else (
        echo [ERROR] DLL generated but export ZEC_ExtractAll is missing
        del /f /q "!BIN_DIR!\zumaextracolor.dll" >nul 2>&1
    )
) else (
    echo [ERROR] Compile zumaextracolor.dll failed
)

if exist "!BIN_DIR!\zumaextracolor.dll" (
    for %%A in ("!BIN_DIR!\zumaextracolor.dll") do echo [READY] binary\zumaextracolor.dll - %%~zA bytes
) else (
    echo [ERROR] Failed to produce binary\zumaextracolor.dll
)
echo.

echo -------------------------------------------------------
echo  [FILE 4/4] Compiling and Building binary\Zuma.exe ...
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

REM 1. Inject static sidecar imports into .zdata (zumaextrapath.dll, zumawebp.dll, zumaextracolor.dll)
if exist ".builder\patch_imports.py" (
    echo [PATCHING] Injecting static sidecar imports into .zdata...
    "!PYTHON_BIN!" ".builder\patch_imports.py" "!SRC_ZUMA_VANILLA!" "!BIN_DIR!\Zuma.exe"
    if !ERRORLEVEL! neq 0 (
        echo [ERROR] patch_imports.py failed
        set "ALL_OK=0"
        goto BuildSummary
    )
) else (
    copy /y "!SRC_ZUMA_VANILLA!" "!BIN_DIR!\Zuma.exe" >nul
)

REM 2. Automated Mod Binary Synthesis (apply 11-ball colors mod via .zcol and zumaextracolor.dll)
if exist "!BIN_DIR!\Zuma.exe" (
    if exist ".builder\patch_extracolor.py" (
        echo [PATCHING] Applying 11-ball colors mod via .zcol and zumaextracolor.dll...
        "!PYTHON_BIN!" ".builder\patch_extracolor.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
        if !ERRORLEVEL! equ 0 (
            set "BUILD_SUCCESS=1"
            echo [OK] Extra colors mod applied
        ) else (
            echo [ERROR] patch_extracolor.py failed
            set "ALL_OK=0"
            goto BuildSummary
        )
    ) else (
        echo [ERROR] .builder\patch_extracolor.py not found
        set "ALL_OK=0"
        goto BuildSummary
    )
)

REM 3. Install animated WebP hooks into Zuma.exe
set "PATCH_OK=0"
if "!BUILD_SUCCESS!"=="1" (
    if exist ".builder\patch_anim_hook.py" (
        echo [PATCHING] Applying animated WebP hook...
        "!PYTHON_BIN!" ".builder\patch_anim_hook.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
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
        "!PYTHON_BIN!" ".builder\patch_extrapath.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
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
        "!PYTHON_BIN!" ".builder\patch_extrapath_stage2.py" "!BIN_DIR!\Zuma.exe" "!BIN_DIR!\Zuma.exe"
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
    for %%A in ("!BIN_DIR!\Zuma.exe") do echo  [OK] .\binary\Zuma.exe          - %%~zA bytes
) else (
    echo  [MISSING] .\binary\Zuma.exe
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\zumawebp.dll" (
    for %%A in ("!BIN_DIR!\zumawebp.dll") do echo  [OK] .\binary\zumawebp.dll       - %%~zA bytes
) else (
    echo  [MISSING] .\binary\zumawebp.dll
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\zumaextrapath.dll" (
    for %%A in ("!BIN_DIR!\zumaextrapath.dll") do echo  [OK] .\binary\zumaextrapath.dll  - %%~zA bytes
) else (
    echo  [MISSING] .\binary\zumaextrapath.dll
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\zumaextracolor.dll" (
    for %%A in ("!BIN_DIR!\zumaextracolor.dll") do echo  [OK] .\binary\zumaextracolor.dll - %%~zA bytes
) else (
    echo  [MISSING] .\binary\zumaextracolor.dll
    set "ALL_OK=0"
)

if not "!PATCH_OK!"=="1" (
    echo  [MISSING] anim hook not installed in Zuma.exe
    set "ALL_OK=0"
)

if exist "!BIN_DIR!\Zuma.exe" if exist ".builder\verify_pe.py" (
    echo.
    "!PYTHON_BIN!" ".builder\verify_pe.py" "!BIN_DIR!\Zuma.exe" "%BASE_DIR%\Zuma.exe" "!BIN_DIR!"
    if !ERRORLEVEL! neq 0 (
        set "ALL_OK=0"
    )
)

echo =======================================================

if "!ALL_OK!"=="1" (
    echo.
    echo  [SUCCESS] All 4 mod binaries are ready in .\binary!
    echo.
) else (
    echo.
    echo  [WARNING] Some files could not be generated. Check log above.
    echo.
)

if "!NON_INTERACTIVE!"=="0" pause
exit /b 0
