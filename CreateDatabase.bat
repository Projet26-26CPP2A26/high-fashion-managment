@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Database\create.ps1"
pause
