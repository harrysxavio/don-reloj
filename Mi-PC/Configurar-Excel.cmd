@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
    python "%~dp0Configurar-Excel.py"
) else (
    py -3 "%~dp0Configurar-Excel.py"
)
pause
