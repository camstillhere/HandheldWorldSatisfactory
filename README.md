<p align="center"><img src="docs/icon.png" width="256" alt="FICSMAS Snow Globe"></p>

# FICSMAS Snow Globe

A Satisfactory mod: a hand-held FICSMAS snow globe holding a live view of the world around you. Made for the FICSMAS Competition 2026 (Mod Creation).

<p align="center">
  <img src="docs/globe-view.png" width="45%" alt="Gift-wrapped factory and a candy cane seen inside the globe">
  <img src="docs/globe-on-belt.png" width="52%" alt="Snow globes riding a conveyor belt">
</p>

## Download and install (Windows)
1. Install the Satisfactory Mod Loader (SML) 3.12.1 or newer. The Satisfactory Mod Manager does this for you.
2. Close the game.
3. Download `ficsmas_snow_globe_handheld_map-manual-0.1.1.zip` from the [v0.1.1 release](https://github.com/camstillhere/HandheldWorldSatisfactory/releases/tag/v0.1.1).
4. Unzip it into `Satisfactory\FactoryGame\Mods\`.

## Get it
The snow globe is a reward of the last FICSMAS research in the MAM (Giant FICSMAS Tree: Upgrade 4, 500 stars), alongside the Wonder Star. If you already researched it, the recipe unlocks within half a minute of loading. Craft the globe at the Equipment Workshop from one each of snow, ornament bundle, wreath, star and bow.

## Use
| Control | What it does |
|---|---|
| Equip | Hold the globe; it shows the land around you |
| Primary fire | Step into the navigator, and again to step out |
| W A S D | Move the view (your character stays put) |
| Mouse | Turn the view and raise or lower it |
| Right click | Zoom in a step, then wrap back out |
| F10 | Cycle the three stand designs |
| F11 | Show or hide the position marker |

## How it works
A scene capture of the surroundings is shown on a flat disc inside a glass sphere. The stand tilts with the view. Snow is a small instanced-mesh simulation that rests on the floor and swirls when shaken.

## AI Usage Transparency
AI tools were used to help write the source code and the actual handheld item. All in-game 3D meshes come from the base game or are simple engine shapes.

## Build
Requires the Satisfactory Mod Loader (SML) starter project, UE 5.6 CSS and Alpakit.

1. Put this folder in `Mods/ficsmas_snow_globe_handheld_map` and build the editor target.
2. Run each script below, in this order, on a fresh clone (generated assets are not checked in):

        UnrealEditor-Cmd.exe FactoryGame.uproject -run=pythonscript -script=<path to>/Tools/make_materials.py -unattended -NullRHI

   then the same command for `Tools/make_item_assets.py` and `Tools/make_content.py`.
3. Package with Alpakit.

## Credits
Uses FICSMAS meshes and materials already in the game, property of Coffee Stain Studios.

MIT licensed. Author: Cameron Stiller (CamStillHere).
