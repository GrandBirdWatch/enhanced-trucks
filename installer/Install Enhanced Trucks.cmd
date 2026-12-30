@echo off
setlocal
echo Extract the ZIP first. Choose the VISE root of VODKA or native LMB.
echo First install uses the local GTA VI reversing sound and may download verified vicerpf and FFmpeg tools.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0installer\Install.ps1"
set "result=%errorlevel%"
pause
exit /b %result%
