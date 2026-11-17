@echo off
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  echo Python is missing. Install Python 3.11 or 3.12 from python.org with the Python launcher enabled.
  pause
  exit /b 1
)
py -3 build_aurexa.py %*
if errorlevel 1 (
  echo.
  echo Build stopped. Copy the error above so we can fix it.
)
pause
