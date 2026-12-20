@echo off
setlocal enabledelayedexpansion
if not exist build mkdir build

REM Every src\*.c except main.c and ui.c is "core" (shared by game and tests),
REM so files added by teammates are picked up automatically.
set "CORE="
for %%f in (src\*.c) do (
    if /I not "%%~nxf"=="main.c" if /I not "%%~nxf"=="ui.c" set "CORE=!CORE! %%f"
)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
)
if defined VSINSTALL (
    if exist "!VSINSTALL!\VC\Auxiliary\Build\vcvars64.bat" (
        call "!VSINSTALL!\VC\Auxiliary\Build\vcvars64.bat" >nul
    )
)

where cl >nul 2>&1
if %ERRORLEVEL%==0 (
    echo Building with MSVC cl...
    cl /nologo /W4 /O2 /D_CRT_SECURE_NO_WARNINGS /Iinclude /Fo:build\ /Fe:build\tower_defense.exe src\main.c src\ui.c !CORE! || exit /b 1
    cl /nologo /W4 /O2 /D_CRT_SECURE_NO_WARNINGS /Iinclude /Fo:build\ /Fe:build\test_game.exe tests\test_game.c !CORE! || exit /b 1
    echo Build succeeded: build\tower_defense.exe and build\test_game.exe
    exit /b 0
)

where gcc >nul 2>&1
if %ERRORLEVEL%==0 (
    echo Building with gcc...
    gcc -Wall -Wextra -std=c11 -O2 -Iinclude src/main.c src/ui.c !CORE:\=/! -lm -o build/tower_defense.exe || exit /b 1
    gcc -Wall -Wextra -std=c11 -O2 -Iinclude tests/test_game.c !CORE:\=/! -lm -o build/test_game.exe || exit /b 1
    echo Build succeeded: build/tower_defense.exe and build/test_game.exe
    exit /b 0
)

echo Error: Neither MSVC cl nor gcc found in PATH.
exit /b 1
