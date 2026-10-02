@echo off
setlocal
title LLM Server
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\Start-Server.ps1"
set "serverExit=%errorlevel%"
if not "%serverExit%"=="0" pause
exit /b %serverExit%
