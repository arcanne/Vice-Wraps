#!/bin/sh
# Builds Vice Wraps.exe and the plugins into source/out. Needs Zig (or: pip install ziglang), and editor/blob.cpp (see README.md).
set -e
cd "$(dirname "$0")"; HERE=$(pwd); mkdir -p out
if command -v zig >/dev/null; then ZIG=zig; else ZIG="python3 -m ziglang"; fi
CXX="$ZIG c++ -target x86_64-windows-gnu -std=c++20"
cd "$HERE/vice-wraps-plugin"; $CXX -O2 -s -I ../libraries/vise -shared vice-wraps.cpp -o ../out/vice-wraps.asi
cd "$HERE/window-tints-plugin"; $CXX -O2 -s -I ../libraries/vise -shared window-tints.cpp -o ../out/window-tints.asi
cd "$HERE/decal-packs-plugin"; $CXX -O2 -s -I ../libraries/vise -shared vice-wraps-packs.cpp -o ../out/vice-wraps-packs.asi -lgdiplus -lole32 -luser32
cd "$HERE/rims-plugin"; $CXX -O2 -s -I ../libraries/vise -shared vice-wraps-rims.cpp -o ../out/vice-wraps-rims.asi
cd "$HERE/editor"
[ -f blob.cpp ] || { echo "The plugins are done. Vice Wraps.exe also needs editor/blob.cpp: see README.md"; exit 1; }
$ZIG rc /:auto-includes none icon.rc ../out/icon.res
$CXX -O3 -w -municode -s -static -Wl,--subsystem,windows -I ../libraries/nanosvg app.cpp svg.cpp blob.cpp stickers.cpp shapes.cpp ../out/icon.res \
  -o "../out/Vice Wraps.exe" -lgdiplus -lgdi32 -luser32 -lshell32 -lshlwapi -lole32 -lcomdlg32 -lwindowscodecs -luuid
echo "Done: source/out"
