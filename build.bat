@echo off
echo Compiling Early Warning System for Student Academic Performance...
gcc -Wall -Wextra -Wpedantic -std=c11 -O2 src\main.c src\analysis.c src\storage.c src\ui.c -o student_ews.exe -lm
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed.
    exit /b %ERRORLEVEL%
)
echo [OK] Build succeeded: student_ews.exe
echo Run: student_ews.exe --demo
