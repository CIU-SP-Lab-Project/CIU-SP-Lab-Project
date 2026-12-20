@echo off
REM Member 2 tests only: enemies, targeting, movement, attacks. Needs gcc or MSVC (cl) in PATH.
if not exist build mkdir build
where gcc >nul 2>&1
if %ERRORLEVEL%==0 (
    gcc -Wall -Wextra -std=c11 -Iinclude tests/test_member2.c src/map.c src/tower.c src/enemy.c src/combat.c -lm -o build/test_member2.exe || exit /b 1
    build\test_member2.exe
    exit /b %ERRORLEVEL%
)
where cl >nul 2>&1
if %ERRORLEVEL%==0 (
    cl /nologo /W4 /D_CRT_SECURE_NO_WARNINGS /Iinclude /Fo:build\ /Fe:build\test_member2.exe tests\test_member2.c src\map.c src\tower.c src\enemy.c src\combat.c || exit /b 1
    build\test_member2.exe
    exit /b %ERRORLEVEL%
)
echo Error: neither gcc nor cl found in PATH.
exit /b 1
