@echo off
rem ============================================================
rem  Keil MDK command-line build wrapper for Trae tasks
rem  Usage: build_keil.bat [b^|r]   b=build (default), r=rebuild
rem  UV4 exit code: 0=ok, 1=warnings, 2+=errors
rem ============================================================
cd /d "%~dp0"
set MODE=b
if /i "%1"=="r" set MODE=r

"C:\Keil_v5\UV4\UV4.exe" -%MODE% 5.6_Breath_LED.uvprojx -o build_trae.log
set EC=%ERRORLEVEL%
type build_trae.log
if %EC% leq 1 (exit /b 0) else (exit /b %EC%)