@echo off
title Logs del Servidor
echo Mostrando registros (Logs) en tiempo real...
echo Presiona Ctrl+C para salir.
pm2 logs sonoff-dashboard
pause
