@echo off
setlocal
echo Extract the ZIP first. Keep VODKA running for hot reload.
echo First install uses the local GTA VI reversing sound and may download verified vicerpf and FFmpeg tools.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0installer\Install.ps1"
set "result=%errorlevel%"
pause
exit /b %result%
