@echo off
title Reiniciar Servidor Dashboard
echo Reiniciando el servicio...
pm2 restart sonoff-dashboard
echo.
echo Servicio reiniciado.
pause
