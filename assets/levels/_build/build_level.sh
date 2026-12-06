#!/bin/sh
# Rebuild the fridge level (.blend, .fbx, .glb, textures), then the preview renders and PDF.
# Run from anywhere:  sh assets/levels/_build/build_level.sh
set -e
B=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
D=$(cd "$(dirname "$0")" && pwd)
"$B" -b --factory-startup --python "$D/fridge_level.py"
"$B" -b --factory-startup --python "$D/render_previews.py"
# The PDF needs reportlab + Pillow (python3 -m pip install reportlab pillow)
python3 "$D/make_pdf.py"
