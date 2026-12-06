#!/bin/sh
# Rebuild every character (.blend, .fbx, .glb, textures, previews) from the scripts.
# Run from anywhere:  sh assets/characters/_build/build_all.sh
set -e
B=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
D=$(cd "$(dirname "$0")" && pwd)
"$B" -b --factory-startup --python "$D/sandwich.py" -- toast
"$B" -b --factory-startup --python "$D/sandwich.py" -- club
"$B" -b --factory-startup --python "$D/fillings.py"
"$B" -b --factory-startup --python "$D/stack_preview.py"
"$B" -b --factory-startup --python "$D/pickle_enemy.py"
"$B" -b --factory-startup --python "$D/soda_can.py"
"$B" -b --factory-startup --python "$D/lineup.py"
"$B" -b --factory-startup --python "$D/verify.py"
