#!/bin/sh
# Rebuild Cramwich's Unreal content from the Blender exports.
#   sh Tools/build_content.sh                       # every stage
#   CRAMWICH_STAGES=level sh Tools/build_content.sh # just the map
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
"$UE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$HERE/CramwichGame.uproject" -run=pythonscript \
  -script="$HERE/Tools/ue_import.py" -unattended -nosplash -nullrhi -nop4 -stdout -FullStdOutLogOutput
