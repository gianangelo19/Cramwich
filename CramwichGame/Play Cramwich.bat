@echo off
rem Double-click to play Cramwich on Windows. It runs the game through Unreal Editor (5.8 or later) in game mode,
rem and builds the code first: the first time takes a few minutes, later only seconds unless the code changed.
rem   Full screen:            "Play Cramwich.bat" -fullscreen
rem   Unreal somewhere else:  set UE_ROOT=D:\Epic Games\UE_5.8   before running this
setlocal
cd /d "%~dp0"
if not defined UE_ROOT for /f "usebackq delims=" %%P in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\find_unreal.ps1"`) do set "UE_ROOT=%%P"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if defined UE_ROOT if exist "%EDITOR%" goto have_unreal
echo Unreal Engine 5.8 or later wasn't found.
echo Install it with the Epic Games Launcher, or set UE_ROOT to the folder it is in, for example:
echo   set UE_ROOT=D:\Epic Games\UE_5.8
pause
exit /b 1

:have_unreal
echo Using Unreal Engine in "%UE_ROOT%"
if not exist "Binaries\Win64\UnrealEditor-CramwichGame.dll" echo Building Cramwich for the first time. This takes a few minutes...
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" CramwichGameEditor Win64 Development -Project="%CD%\CramwichGame.uproject" -WaitMutex
if not errorlevel 1 goto play
echo.
echo The build failed. It needs Visual Studio 2022 with the "Game development with C++" workload.
pause
exit /b 1

:play
start "" "%EDITOR%" "%CD%\CramwichGame.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash %*
