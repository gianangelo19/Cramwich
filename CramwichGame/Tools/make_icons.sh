#!/bin/sh
# Rebuilds the app icons from Cramwich_Logo.png (at the top of the repository), on a Mac:
#   Build/Windows/Application.ico                 the Windows .exe's icon
#   Build/Mac/Application.icns                    the packaged Mac app's icon
#   Build/Mac/Resources/Assets.xcassets           the same, for Xcode builds
#   Content/Cramwich/Icon/CramwichIcon.png        the Dock icon while playing from the editor build
#   ../docs/images/logo.png                       the README's logo
# Run from CramwichGame/:  sh Tools/make_icons.sh
set -e
cd "$(dirname "$0")/.."
LOGO="../Cramwich_Logo.png"
ENGINE_ASSETS="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}/Engine/Build/Mac/Resources/Assets.xcassets"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

swiftc -O Tools/make_icons.swift -o "$WORK/make_icons"
"$WORK/make_icons" "$LOGO" "$WORK/out"

mkdir -p Build/Windows Build/Mac Content/Cramwich/Icon ../docs/images
cp "$WORK/out/Application.ico" Build/Windows/Application.ico

# Mac: an .iconset becomes Application.icns; the asset catalog takes the same pictures under the same names
SET="$WORK/Application.iconset"
mkdir -p "$SET"
for n in 16 32 128 256 512; do
	cp "$WORK/out/tile_$n.png" "$SET/icon_${n}x${n}.png"
	cp "$WORK/out/tile_$((n * 2)).png" "$SET/icon_${n}x${n}@2x.png"
done
iconutil -c icns "$SET" -o Build/Mac/Application.icns
rm -rf Build/Mac/Resources/Assets.xcassets
mkdir -p Build/Mac/Resources/Assets.xcassets/AppIcon.appiconset
cp "$ENGINE_ASSETS/Contents.json" Build/Mac/Resources/Assets.xcassets/
cp "$ENGINE_ASSETS/AppIcon.appiconset/Contents.json" Build/Mac/Resources/Assets.xcassets/AppIcon.appiconset/
cp "$SET"/icon_*.png Build/Mac/Resources/Assets.xcassets/AppIcon.appiconset/

cp "$WORK/out/tile_512.png" Content/Cramwich/Icon/CramwichIcon.png
cp "$WORK/out/cutout_256.png" ../docs/images/logo.png
echo "Icons made."
