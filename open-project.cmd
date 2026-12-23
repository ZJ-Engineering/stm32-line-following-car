@echo off
setlocal
cd /d "%~dp0"
if not exist "%~dp0Project.uvprojx" (
  echo Project.uvprojx is missing from this folder.
  pause
  exit /b 1
)
if exist "C:\Keil_v5\UV4\UV4.exe" (
  start "" "C:\Keil_v5\UV4\UV4.exe" "%~dp0Project.uvprojx"
  exit /b 0
)
start "" "%~dp0Project.uvprojx"
