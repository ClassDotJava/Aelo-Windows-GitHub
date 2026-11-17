@echo off
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  echo Python is missing. Install Python 3.11 or 3.12 with the Python launcher.
  pause
  exit /b 1
)
py -3 build_aurexa.py --installer %*
if errorlevel 1 (
  echo.
  echo Installer build stopped. Copy the error above so we can fix it.
  pause
  exit /b 1
)
echo.
echo Open the dist folder for your Setup.exe and matching Source.zip.
pause
