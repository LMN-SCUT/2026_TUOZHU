@echo off
chcp 437 >nul
title Serial Monitor
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0serial_monitor.ps1"
