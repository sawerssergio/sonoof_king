@echo off
cd /d "%~dp0"
title Sonoff Dashboard Server
echo Iniciando Dashboard DomoticaKing...
echo.
echo Presiona Ctrl+C para detener.
node server.js
pause
