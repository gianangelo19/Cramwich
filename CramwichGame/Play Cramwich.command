#!/bin/sh
# Double-click to play the Cramwich prototype (runs the game through Unreal Editor 5.8 in game mode).
#   Fullscreen:  sh "Play Cramwich.command" -fullscreen
cd "$(dirname "$0")"
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
exec "$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/CramwichGame.uproject" \
  -game -windowed -ResX=1600 -ResY=900 -nosplash "$@"
