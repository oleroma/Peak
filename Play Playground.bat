@echo off
rem Starts the playground of Off Kilter, with stairs and invaders who walk and run over them, in a 1600x900 window. Each session keeps its own log in build\logs.
cd /d "%~dp0"
if not exist build\logs mkdir build\logs
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH-mm-ss"') do set STAMP=%%t
start "" "D:\Unreal\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Peak.uproject" -game -windowed -PeakPlayground -ResX=1600 -ResY=900 -nosplash "-abslog=%~dp0build\logs\playground_%STAMP%.log"
