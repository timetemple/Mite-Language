@echo off
title Mite Script - %~nx1
"%~dp0mite.exe" %*
echo.
echo [Mite finished - press any key to close]
pause >nul
