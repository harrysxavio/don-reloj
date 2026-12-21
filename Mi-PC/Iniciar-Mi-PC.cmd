@echo off
setlocal
cd /d "%~dp0"
set "V=%LOCALAPPDATA%\DonPC\venv"
if not exist "%V%\Scripts\python.exe" (
  where py >nul 2>nul
  if errorlevel 1 (
    python -m venv "%V%"
  ) else (
    py -3 -m venv "%V%"
  )
  if errorlevel 1 goto failed
)
"%V%\Scripts\python.exe" -c "import psutil, bleak" >nul 2>nul
if errorlevel 1 (
  "%V%\Scripts\python.exe" -m pip install --disable-pip-version-check -r "%~dp0requirements.txt"
  if errorlevel 1 goto failed
)
"%V%\Scripts\python.exe" "%~dp0Don-PC.py"
if errorlevel 1 goto failed
exit /b 0
:failed
echo No se pudo iniciar Don PC. Revisa Python, conectividad inicial y Bluetooth.
pause
exit /b 1
