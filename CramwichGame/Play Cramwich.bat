@echo off
rem Double-click to play Cramwich on Windows. It runs the game through Unreal Editor 5.8 in game mode,
rem and builds the code first if it hasn't been built yet.
rem   Full screen:            "Play Cramwich.bat" -fullscreen
rem   Unreal somewhere else:  set UE_ROOT=D:\Epic Games\UE_5.8   before running this
setlocal
cd /d "%~dp0"
if not defined UE_ROOT set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if exist "%EDITOR%" goto have_unreal
echo Unreal Engine 5.8 wasn't found in "%UE_ROOT%".
echo Install it with the Epic Games Launcher, or set UE_ROOT to the folder it is in.
pause
exit /b 1

:have_unreal
if exist "Binaries\Win64\UnrealEditor-CramwichGame.dll" goto play
echo Building Cramwich for the first time. This takes a few minutes...
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" CramwichGameEditor Win64 Development -Project="%CD%\CramwichGame.uproject" -WaitMutex
if not errorlevel 1 goto play
echo.
echo The build failed. It needs Visual Studio with the "Game development with C++" workload.
pause
exit /b 1

:play
start "" "%EDITOR%" "%CD%\CramwichGame.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash %*
