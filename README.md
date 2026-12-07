# Handheld World

A Satisfactory mod: a hand-held FICSMAS snow globe holding a live view of the world around you. Made for the FICSMAS Competition 2026 (Mod Creation).

## Use
Equip the item, hold it, press primary fire to navigate (WASD to move, mouse to turn and tilt). Mouse wheel (or + and -) zooms the view, F10 cycles the globe base.

## How it works
A scene capture of the world around you is shown on a flat disc inside a glass sphere . The stand tilts with the view. Snow is a small instanced-mesh simulation that rests on the floor and swirls when shaken.

## Build
Requires the Satisfactory Mod Loader (SML) starter project, UE 5.6 CSS and Alpakit. Put this folder in `Mods/HandheldWorld`, build the editor target, then generate the materials and item assets:

    UnrealEditor-Cmd.exe FactoryGame.uproject -run=pythonscript -script=Tools/make_materials.py -unattended -NullRHI
    python Tools/make_icon.py Tools/out/icon.png   (then run Tools/make_item_assets.py the same way)

Package with Alpakit. The materials are created by the script, so no binary assets are checked in.

## Credits
Uses meshes and materials from the game's FICSMAS content (ornaments, wreath, bow, star, gifts), property of Coffee Stain Studios.

MIT licensed. Author: Cameron Stiller (CamStillHere).
