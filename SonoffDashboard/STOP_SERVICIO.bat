@echo off
title Detener Servidor Dashboard
echo Deteniendo el servicio...
pm2 stop sonoff-dashboard
echo.
echo Servicio detenido.
pause
