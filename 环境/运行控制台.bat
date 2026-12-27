@echo off
chcp 65001 >nul
title 环境监测数据记录与统计分析系统 - 控制台版
cd /d "%~dp0"
env_monitor.exe
echo.
pause
