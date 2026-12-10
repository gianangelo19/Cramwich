#!/bin/sh
# Packages Cramwich as a Mac app (Shipping) into Packaged/Mac/Cramwich.app.
# Run from CramwichGame/:   sh Tools/package_mac.sh
# Unreal somewhere else:    UE_ROOT="/path/to/UE_5.8" sh Tools/package_mac.sh
# Put the Google sign-in client file in Content/Cramwich/Auth/GoogleClient.json first, or the app can't sign in.
set -e
cd "$(dirname "$0")/.."
UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
if [ ! -x "$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" ]; then
	echo "Unreal Engine 5.8 wasn't found in $UE_ROOT. Set UE_ROOT to the folder it is in."
	exit 1
fi
if [ ! -f Content/Cramwich/Auth/GoogleClient.json ]; then
	echo "Note: Content/Cramwich/Auth/GoogleClient.json is missing, so this build can't sign in to Google."
	echo "      Players can still paste their own Gemini key. See Content/Cramwich/Auth/README.txt."
fi
LOG="$PWD/Saved/Logs/package_mac.log"
mkdir -p Saved/Logs
"$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PWD/CramwichGame.uproject" \
	-platform=Mac -clientconfig=Shipping -build -cook -stage -pak -package -archive -archivedirectory="$PWD/Packaged" \
	-nop4 -utf8output -unattended 2>&1 | tee "$LOG"
# tee hides Unreal's exit code; the log still says whether it worked
grep -q "BUILD SUCCESSFUL\|ExitCode=0 (Success)" "$LOG" || { echo "Packaging failed. The log is $LOG"; exit 1; }
# a material that fails to compile is swapped for a blank one without stopping the build (the retro filter went missing that way)
if grep -q "Failed to compile Material" "$LOG"; then
	grep "Failed to compile Material\|error:" "$LOG" | sort -u
	echo "A material didn't compile for the packaged game (above), so the app would look wrong. The log is $LOG"
	exit 1
fi
# Unreal names the bundle after the target and config; players see Cramwich
if [ -d Packaged/Mac/CramwichGame-Mac-Shipping.app ]; then
	rm -rf Packaged/Mac/Cramwich.app
	mv Packaged/Mac/CramwichGame-Mac-Shipping.app Packaged/Mac/Cramwich.app
fi
echo "Done: $PWD/Packaged/Mac/Cramwich.app"
