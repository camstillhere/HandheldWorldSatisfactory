# Handheld World

A Satisfactory mod: a hand-held miniature of the world around you. A snow globe during FICSMAS and winter, a build-gun-blue hologram map otherwise. Made for the FICSMAS Competition 2026 (Mod Creation).

## Use
Equip the item, hold it, press primary fire to navigate (WASD to move, mouse to turn and tilt). Right click switches between globe and hologram. F9 cycles the look, F10 cycles the globe base.

## How it works
A scene capture of the world around you is shown on a flat disc inside a glass sphere (or as a hologram). The stand tilts with the view. Snow is a small instanced-mesh simulation that rests on the floor and swirls when shaken.

## Build
Requires the Satisfactory Mod Loader (SML) starter project, UE 5.6 CSS and Alpakit. Put this folder in `Mods/HandheldWorld`, build the editor target, then generate the materials:

    UnrealEditor-Cmd.exe FactoryGame.uproject -run=pythonscript -script=Tools/make_materials.py -unattended -NullRHI

Package with Alpakit. The materials are created by the script, so no binary assets are checked in.

## Credits
Uses meshes and materials from the game's FICSMAS content (ornaments, wreath, bow, star, gifts), property of Coffee Stain Studios.

MIT licensed. Author: Cameron Stiller (CamStillHere).
