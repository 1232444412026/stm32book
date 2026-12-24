@echo off
cd /d "%~dp0"
set MODE=b
if /i "%1"=="r" set MODE=r
"C:\Keil_v5\UV4\UV4.exe" -%MODE% 5.7.3_TIM3_InputCapture.uvprojx -o build_trae.log
set EC=%ERRORLEVEL%
type build_trae.log
if %EC% leq 1 (exit /b 0) else (exit /b %EC%)
