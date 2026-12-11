# Packages Cramwich for Windows (Shipping) into Packaged\Windows\, with CramwichGame.exe inside, and zips it as
# Packaged\Cramwich-Windows.zip to share. Double-click Tools\package_windows.bat, or from CramwichGame\ run:
#   powershell -ExecutionPolicy Bypass -File Tools\package_windows.ps1
# Needs Unreal Engine 5.8 or later and Visual Studio 2022 with the "Game development with C++" workload.
# Unreal somewhere else:  set UE_ROOT=D:\Epic Games\UE_5.8   before running this
# Put the Google sign-in client file in Content\Cramwich\Auth\GoogleClient.json first, or the game can't sign in.
Set-Location (Split-Path $PSScriptRoot -Parent)
$root = $env:UE_ROOT
if (-not $root) { $root = & "$PSScriptRoot\find_unreal.ps1" }
if (-not $root -or -not (Test-Path "$root\Engine\Build\BatchFiles\RunUAT.bat")) {
	Write-Host "Unreal Engine 5.8 or later wasn't found. Set UE_ROOT to the folder it is in."
	exit 1
}
Write-Host "Using Unreal Engine in $root"
if (-not (Test-Path 'Content\Cramwich\Auth\GoogleClient.json')) {
	Write-Host "Note: Content\Cramwich\Auth\GoogleClient.json is missing, so this build can't sign in to Google."
	Write-Host "      Players can still paste their own Gemini key. See Content\Cramwich\Auth\README.txt."
}
New-Item -ItemType Directory -Force 'Saved\Logs' | Out-Null
$log = "$PWD\Saved\Logs\package_windows.log"
$project = "$PWD\CramwichGame.uproject"
$archive = "$PWD\Packaged"

# cmd merges Unreal's error output into its normal output, so PowerShell shows it as plain lines
cmd /c "`"$root\Engine\Build\BatchFiles\RunUAT.bat`" BuildCookRun -project=`"$project`" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory=`"$archive`" -prereqs -nop4 -utf8output -unattended 2>&1" |
	Tee-Object -Variable output
$code = $LASTEXITCODE
$output | Set-Content -Encoding UTF8 $log
if ($code -ne 0 -or -not ($output -match 'BUILD SUCCESSFUL|ExitCode=0 \(Success\)')) {
	Write-Host ""
	Write-Host "Packaging failed. The log above says why; it is also in $log"
	exit 1
}
# a material that fails to compile is swapped for a blank one without stopping the build (the retro filter went missing that way)
$bad = $output | Select-String 'Failed to compile Material' | Sort-Object -Unique
if ($bad) {
	$bad | ForEach-Object { Write-Host $_ }
	Write-Host "A material didn't compile for the packaged game (above), so it would look wrong. The log is $log"
	exit 1
}

# the zip holds one folder, Cramwich, so unzipping it doesn't scatter files. The debug symbols (.pdb, about 240 MB) stay
# in Packaged\Windows for reading crash reports; players don't need them.
$dir = "$archive\Windows"
$zip = "$archive\Cramwich-Windows.zip"
Write-Host "Zipping $dir ..."
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
Remove-Item -Force $zip -ErrorAction SilentlyContinue
$out = [System.IO.Compression.ZipFile]::Open($zip, 'Create')
try {
	foreach ($f in Get-ChildItem -Recurse -File $dir | Where-Object { $_.Extension -ne '.pdb' }) {
		$name = 'Cramwich/' + $f.FullName.Substring($dir.Length + 1).Replace('\', '/')
		[System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($out, $f.FullName, $name, 'Optimal') | Out-Null
	}
}
finally {
	$out.Dispose()
}
Write-Host ""
Write-Host "Done: $dir\CramwichGame.exe"
Write-Host "To share it: $zip"
