# Prints the folder of an Unreal Engine 5.8 or later 5.x install, for Play Cramwich.bat and package_windows.bat.
# Looks where the Epic Games Launcher records its installs first, then in the usual folders. Prints nothing if none is found.
$ErrorActionPreference = 'SilentlyContinue'
$found = @()

function Add-Engine([string]$Dir) {
	if ($Dir -and (Test-Path (Join-Path $Dir 'Engine\Binaries\Win64\UnrealEditor.exe'))) {
		$file = Join-Path $Dir 'Engine\Build\Build.version'
		$v = Get-Content -Raw $file | ConvertFrom-Json
		if ($v.MajorVersion -eq 5 -and $v.MinorVersion -ge 8) {
			$script:found += [pscustomobject]@{ Minor = [int]$v.MinorVersion; Dir = $Dir.TrimEnd('\') }
		}
	}
}

# the launcher's own list of what it installed, wherever it put it
$list = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
foreach ($i in (Get-Content -Raw $list | ConvertFrom-Json).InstallationList) {
	if ($i.AppName -match '^UE_5\.\d+$') { Add-Engine $i.InstallLocation }
}
# engines registered by an installed or source build
foreach ($k in Get-ChildItem 'HKLM:\SOFTWARE\EpicGames\Unreal Engine') {
	Add-Engine (Get-ItemProperty $k.PSPath).InstalledDirectory
}
# the launcher's default folder, and a few common custom ones
foreach ($root in @("$env:ProgramFiles\Epic Games", "$env:SystemDrive\", 'D:\Epic Games', 'D:\')) {
	foreach ($d in Get-ChildItem -Directory -Path $root -Filter 'UE_5.*') { Add-Engine $d.FullName }
}

# the project was made with 5.8, so prefer the oldest version that's new enough
$best = $found | Sort-Object Minor | Select-Object -First 1
if ($best) { Write-Output $best.Dir }
