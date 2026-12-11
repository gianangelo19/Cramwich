@echo off
rem Packages Cramwich for Windows (Shipping) into Packaged\Windows\, with CramwichGame.exe inside,
rem and zips it as Packaged\Cramwich-Windows.zip to share. Double-click it, or run it from CramwichGame\.
rem Needs Unreal Engine 5.8 or later and Visual Studio 2022 with the "Game development with C++" workload.
rem Unreal somewhere else:  set UE_ROOT=D:\Epic Games\UE_5.8   before running this
rem The work is done by package_windows.ps1, next to this file.
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0package_windows.ps1"
set "RESULT=%ERRORLEVEL%"
pause
exit /b %RESULT%
