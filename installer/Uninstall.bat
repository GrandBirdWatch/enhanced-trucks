@echo off
setlocal
title Enhanced Trucks: Uninstall
if not exist "%~dp0installer\Install.ps1" goto notextracted
if not exist "%~dp0plugins\EnhancedTrucks.asi" goto notextracted
if not exist "%~dp0setup\python\python.exe" goto notextracted
"%~dp0setup\python\python.exe" -I -B "%~dp0setup\easy.py" uninstall %1
set "result=%errorlevel%"
if %result% lss 0 echo The uninstaller crashed. Run Uninstall.bat again.
echo.
if "%result%"=="0" (timeout /t 5 /nobreak >nul 2>&1) else (pause)
exit /b %result%
:notextracted
echo Extract the whole zip first: right-click it and choose Extract All.
echo Then run Uninstall.bat from the extracted folder.
echo.
pause
exit /b 1
