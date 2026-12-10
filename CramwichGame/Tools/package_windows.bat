@echo off
rem Packages Cramwich for Windows (Shipping) into Packaged\Windows\, with CramwichGame.exe inside.
rem Run from CramwichGame\ (or double-click it in Tools).
rem Needs Unreal Engine 5.8 and Visual Studio 2022 with the "Game development with C++" workload.
rem Unreal somewhere else:  set UE_ROOT=D:\Epic Games\UE_5.8   before running this
rem Put the Google sign-in client file in Content\Cramwich\Auth\GoogleClient.json first, or the game can't sign in.
setlocal
cd /d "%~dp0.."
if not defined UE_ROOT set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"
if exist "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" goto have_unreal
echo Unreal Engine 5.8 wasn't found in "%UE_ROOT%". Set UE_ROOT to the folder it is in.
pause
exit /b 1

:have_unreal
if not exist "Content\Cramwich\Auth\GoogleClient.json" echo Note: Content\Cramwich\Auth\GoogleClient.json is missing, so this build can't sign in to Google. Players can still paste their own Gemini key.
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%CD%\CramwichGame.uproject" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory="%CD%\Packaged" -prereqs -nop4 -utf8output -unattended
if errorlevel 1 goto failed
echo.
echo Done: %CD%\Packaged\Windows\CramwichGame.exe
echo Zip the whole Packaged\Windows folder to share it.
pause
exit /b 0

:failed
echo.
echo Packaging failed. The log above says why; the full log is in the Unreal Engine folder under Engine\Programs\AutomationTool\Saved\Logs.
pause
exit /b 1
