@echo off
rem Builds and imports what is missing, sends the game through the city on High and on Low, and opens the page with the results.
setlocal
cd /d "%~dp0"
title Peak, the tour through the city
set UE=D:\Unreal\UE_5.7\Engine
set PROJECT=%~dp0Peak.uproject
set HERE=%~dp0
set TROUBLE=
echo.
echo   Peak photographs every place of the city and measures how fast it runs, first on High, then on Low.
echo   Nobody has to play. The game starts by itself and closes by itself, twice.
echo.
echo   It takes about half an hour. After an update it can take two hours, because Unreal then prepares models and shaders.
echo   Please leave the PC alone meanwhile: whatever else runs makes the numbers worse.
echo   To stop it, close this window and the game.
echo.
if not exist "%UE%\Binaries\Win64\UnrealEditor.exe" (
	echo   Unreal 5.7 is not in %UE%. Change the line "set UE=" in this file, "Tour Peak.bat", to where it is.
	goto :failed
)
if not exist build\logs mkdir build\logs
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyy-MM-dd_HH-mm-ss"') do set STAMP=%%t
set LOGS=%~dp0build\logs
set OUT=%~dp0Saved\Tour\%STAMP%

echo   1 of 4: building the game. When nothing has changed this takes some seconds.
call "%UE%\Build\BatchFiles\Build.bat" PeakEditor Win64 Development -Project="%PROJECT%" -WaitMutex > "%LOGS%\tour_%STAMP%_build.log" 2>&1
if errorlevel 1 (
	echo.
	findstr /i /c:"error" "%LOGS%\tour_%STAMP%_build.log"
	echo.
	echo   The game could not be built. If Unreal is open, close it and start this again.
	echo   Otherwise the lines above say what is wrong. All of them are in build\logs\tour_%STAMP%_build.log
	goto :failed
)

echo   2 of 4: importing models and textures. Only what is new, but the first time this takes long.
"%UE%\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" -run=pythonscript -script="%HERE:\=/%Content/Python/peak_assets.py" -unattended -nosplash "-abslog=%LOGS%\tour_%STAMP%_import.log" > nul 2>&1
findstr /r /c:"Peak: [0-9]* imported" "%LOGS%\tour_%STAMP%_import.log"
if errorlevel 1 (
	echo   The import did not finish. The tour goes on with what is there, so some models may be missing in the pictures.
	set TROUBLE=1
)
findstr /c:"Peak: could not" "%LOGS%\tour_%STAMP%_import.log" && set TROUBLE=1
findstr /c:", 0 failed of " "%LOGS%\tour_%STAMP%_import.log" > nul || set TROUBLE=1
if not exist Content\Peak\SM_Block.uasset (
	echo   The block that walls and floors are made of is missing, so the pictures will lack bounced light.
	set TROUBLE=1
)

echo   3 of 4: the tour on High. A window opens, stays black for a while and then jumps from place to place.
call :tour High
echo   4 of 4: the tour on Low.
call :tour Low "-PeakTourSkip=switches"

set PYTHON="%UE%\Binaries\ThirdParty\Python3\Win64\python.exe"
if not exist %PYTHON% set PYTHON=python
set BEFORE=
if exist Saved\Tour\Before set BEFORE=--before Saved\Tour\Before
%PYTHON% Tools\tour\sheet.py %BEFORE% "%OUT%\High" "%OUT%\Low" > "%LOGS%\tour_%STAMP%_sheet.log" 2>&1
if not exist "%OUT%\tour.html" (
	type "%LOGS%\tour_%STAMP%_sheet.log"
	echo   The page could not be made, but the pictures and tables are there, in Saved\Tour\%STAMP%
	start "" "%OUT%"
	goto :failed
)
start "" "%OUT%\tour.html"
echo.
if defined TROUBLE (echo   Done, but not everything worked: see above, and the red lines on the page.) else echo   Done. Nothing went wrong.
echo   The page has opened in your browser. It is here, with all pictures beside it: %OUT%\tour.html
echo.
pause
exit /b 0

:tour
start "" /wait "%UE%\Binaries\Win64\UnrealEditor.exe" "%PROJECT%" -game -windowed -ResX=1920 -ResY=1080 -ForceRes -nosplash -unattended -PeakTour -PeakTourLevel=%1 -PeakTourOut=%STAMP%/%1 %~2 "-abslog=%LOGS%\tour_%STAMP%_%1.log"
set CODE=%errorlevel%
if "%CODE%"=="0" (
	echo      complete
	exit /b 0
)
set TROUBLE=1
if "%CODE%"=="2" echo      The game did not start its city.
if "%CODE%"=="3" echo      It took too long and was stopped. What it had measured by then is kept.
if "%CODE%"=="4" echo      Complete, but a picture is missing.
if "%CODE%"=="5" echo      It could not write into %OUT%. Is the disk full?
if "%CODE%"=="6" echo      It found nothing to do.
if %CODE% gtr 6 echo      The game fell over (code %CODE%).
if %CODE% lss 0 echo      The game fell over (code %CODE%).
if "%CODE%"=="1" echo      The game stopped with an error.
echo      Its log is build\logs\tour_%STAMP%_%1.log
exit /b 0

:failed
echo.
pause
exit /b 1
