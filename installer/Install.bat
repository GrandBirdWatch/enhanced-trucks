@echo off
setlocal
title Enhanced Trucks: Install
if not exist "%~dp0installer\Install.ps1" goto notextracted
if not exist "%~dp0plugins\EnhancedTrucks.asi" goto notextracted
if not exist "%~dp0setup\launcher.py" goto notextracted
if not exist "%~dp0setup\python\python.exe" goto notextracted
"%~dp0setup\python\python.exe" -I -B -X utf8 "%~dp0setup\easy.py" install %1
set "result=%errorlevel%"
if %result% lss 0 echo The installer crashed. Extract the zip again into a new folder and run Install.bat there.
echo.
if /I "%~1"=="--plain" exit /b %result%
if "%result%"=="0" (timeout /t 5 /nobreak >nul 2>&1) else (pause)
exit /b %result%
:notextracted
echo Extract the whole zip first: right-click it and choose Extract All.
echo Then run Install.bat from the extracted folder.
echo.
pause
exit /b 1
