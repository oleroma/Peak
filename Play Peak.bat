@echo off
rem Starts Off Kilter in a 1280x720 window. Each session keeps its own log in build\logs.
cd /d "%~dp0"
if not exist build\logs mkdir build\logs
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH-mm-ss"') do set STAMP=%%t
start "" "D:\Unreal\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Peak.uproject" -game -windowed -ResX=1280 -ResY=720 -nosplash "-abslog=%~dp0build\logs\play_%STAMP%.log"
