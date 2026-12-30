# Vice Wraps

Your own decals and window tints for cars in GTA VI story mode. Turn any picture into a decal, place it on a 3D model of the car, and drive it in game.

**[Download the latest version](../../releases/latest)** and get `Vice_Wraps.zip`, not "Source code".

![The editor, with four decals on a black car](editor.jpg)

## What it does

**Decals and wraps**
- Make decals from any picture, or draw them with shapes and text
- Cut out plain backgrounds and add a vinyl border
- Place them on a 3D view of the car, with 206 vehicles to pick from
- Cover the whole car with one pattern, like camo or stripes
- Put them over the windows and windshield too
- Move, resize, flip, copy and repaint them in game with the mouse
- Change their color in game: one color, a gradient, or a round one
- Cars near you get their wraps back after you load, before you get in
- Pick from six decal packs with 48 decals, or make your own packs

**Window tints**
- Tint the whole car or one window at a time
- Add headlight and tail light film, and change the glow colors
- Put chrome on your rims
- Save a look, rims included, and put it on any car

| A whole-car pattern | The decals menu |
|---|---|
| ![A car covered in a camo pattern](whole-car.jpg) | ![The decals menu next to a car](decals-menu.jpg) |

<img src="tints-menu.jpg" width="380" alt="The window tints menu">

*These pictures are drawn by the mod's own code, not taken in the game.*

## What you need

- Game build **1.0.2.1**. Other builds don't work.
- The **VISE** loader, 0.9.8 or newer, with **ViceHook**
- Works on the classic game and on **Tequila**, Native mode too
- About 1.5 GB free, more if you make many wraps

Offline story mode only.

## Install

1. Close the game and back up your save.
2. Copy everything in the zip into the folder that has VISE's `plugins` and `scripts` folders: your `Grand Theft Auto VI` folder, or with Tequila the `Tequila` folder. Copy by hand: Tequila's Mods page skips `Vice Wraps.exe`.
   - **With VISE 1.2.2:** also copy `vise-textures.asi` from `Only for VISE 1.2.2` into `plugins`. Without it, decals you add while playing stay black until you restart.
3. Open `Vice Wraps.exe` and click the car button at the top left. It measures every car, which takes about 10 minutes and only has to be done once.
4. Drop a picture into the window, give it a name and press **Send to Game**.
5. Click **Car** at the top, pick a car, drag your decal onto it and press **Send to Game**.
6. Start the game and get in that car.

To update, copy the new files over the old ones, then open `Vice Wraps.exe` once before you start the game.

## Keys

| Key | What it does |
|---|---|
| Home | Opens the decals menu |
| End | Opens the window tints menu |
| Arrow keys | Nudge the picked decal, more with Shift |
| Hold right mouse | Look around with a menu open |

You can change the Home and End keys in each menu's settings.

## Good to know

- Windows may warn you about `Vice Wraps.exe` because it isn't signed.
- Step 3 downloads [OpenRAGE](https://github.com/Two-Play/openrage) from its GitHub page to read the game's files. It only reads them.
- With Chrome Wheels on, a few other cars in traffic can get chrome rims too, until you restart.
- To share a wrap, send the `.vww` file from `My Decals\Wraps`. To use one, put it there and open `Vice Wraps.exe` once.
- Two cars of the same model can't show different wraps at the same time.
- Decals on windows sometimes need a game restart to show.
- Cracks across windshield decals are new, and may not line up perfectly with the game's own.
- To remove the mod, follow the steps at the end of `READ ME FIRST.txt` in the zip.

## Source code

Everything is here to read: the program and the plugins in [`source`](source), the game menus in [`scripts`](scripts). [`source/README.md`](source/README.md) says what each part does and how to build it.

## Found a bug?

[Open an issue](../../issues) with the car, what you did, and a screenshot. Don't post `Vice Wraps car paint.txt` in public, because it has bits of the game's memory in it. `vise.log` shows your Windows user name.

## Credits

VISE, ViceHook, Kerosene, VI-Stance and OpenRAGE made this possible. The full credits and licenses are in the [`Licenses`](Licenses) folder.

Fan-made. Not made or approved by Rockstar Games.
