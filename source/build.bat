@echo off
rem Builds Vice Wraps.exe and the plugins into source\out. Needs Zig on the PATH, and editor\blob.cpp (see README.md).
setlocal
cd /d "%~dp0"
if not exist out mkdir out
set CXX=zig c++ -target x86_64-windows-gnu -std=c++20
cd vice-wraps-plugin
%CXX% -O2 -s -I ../libraries/vise -shared vice-wraps.cpp -o ../out/vice-wraps.asi || exit /b 1
cd ..\window-tints-plugin
%CXX% -O2 -s -I ../libraries/vise -shared window-tints.cpp -o ../out/window-tints.asi || exit /b 1
cd ..\decal-packs-plugin
%CXX% -O2 -s -I ../libraries/vise -shared vice-wraps-packs.cpp -o ../out/vice-wraps-packs.asi -lgdiplus -lole32 -luser32 || exit /b 1
cd ..\rims-plugin
%CXX% -O2 -s -I ../libraries/vise -shared vice-wraps-rims.cpp -o ../out/vice-wraps-rims.asi || exit /b 1
cd ..\editor
if not exist blob.cpp echo The plugins are done. Vice Wraps.exe also needs editor\blob.cpp: see README.md& exit /b 1
zig rc /:auto-includes none icon.rc ../out/icon.res || exit /b 1
%CXX% -O3 -w -municode -s -static -Wl,--subsystem,windows -I ../libraries/nanosvg app.cpp svg.cpp blob.cpp stickers.cpp shapes.cpp ../out/icon.res -o "../out/Vice Wraps.exe" -lgdiplus -lgdi32 -luser32 -lshell32 -lshlwapi -lole32 -lcomdlg32 -lwindowscodecs -luuid || exit /b 1
echo Done: source\out
