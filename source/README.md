# Source code

| Folder | What it is |
|---|---|
| `editor` | `Vice Wraps.exe`: makes decals, puts them on cars, writes the files for the game |
| `vice-wraps-plugin` | `plugins/vice-wraps.asi`: puts wraps on cars in the game |
| `window-tints-plugin` | `plugins/window-tints.asi`: fits window tints, and gives the menus the mouse |
| `decal-packs-plugin` | `plugins/vice-wraps-packs.asi`: the decal packs, and flipping, copying and coloring decals. Files only |
| `rims-plugin` | `plugins/vice-wraps-rims.asi`: chrome rims, and a car's own paint back after a fresh start |
| `vise-textures-fix` | The change to VISE 1.2.2's `vise-textures.asi` (MIT), against VISE tag `v1.2.2` |
| `libraries` | The VISE plugin headers (MIT) and NanoSVG (zlib) |
| `template` | Makes `editor/blob.cpp`, see below |
| `../scripts` | The menus in the game. VISE runs these as they are, so there is nothing to build |

The code in `window-tints-plugin` is from 0.22.5. The `window-tints.asi` in the release also accepts the game image of Tequila Native, after checking its code. The other plugins match the release.

## Build

Install [Zig](https://ziglang.org/download/), then run `build.bat` on Windows or `build.sh` on Linux. The files land in `source/out`.

## The one file that isn't here

`editor/blob.cpp` holds two small templates, an empty flat model and an empty list of models, that the program fills in. They are based on files of the game, so they aren't in this repository. `template/make_blob.py` makes `blob.cpp` from your own copy of the game, and says at the top what it needs. Without it the plugins still build, but `Vice Wraps.exe` doesn't.

## What the program does outside its own window

- It reads the game's car files to show the cars. It gets OpenRAGE 0.9.0 from its official GitHub page for that, and checks its SHA-256 before opening it (`editor/shapes.cpp`).
- It writes into `mods`, `scripts` and `My Decals` in the game's folder, and keeps the scanned cars in `%LOCALAPPDATA%\Vice Wraps`.
- It uses the internet for nothing else.
