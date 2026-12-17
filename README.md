<div align="center">

# GD Doom

**Play the original Doom natively inside Geometry Dash.**

[![Android build](https://github.com/CanavarIT/gdoom/actions/workflows/build.yml/badge.svg)](https://github.com/CanavarIT/gdoom/actions/workflows/build.yml)
[![Windows build](https://github.com/CanavarIT/gdoom/actions/workflows/windows.yml/badge.svg)](https://github.com/CanavarIT/gdoom/actions/workflows/windows.yml)
![Geometry Dash](https://img.shields.io/badge/Geometry%20Dash-2.2091-brightgreen)
![Geode](https://img.shields.io/badge/Geode-6.1.0-orange)
![License](https://img.shields.io/badge/license-GPLv2-blue)

</div>

## Main menu

A **DOOM** button appears in the bottom row of the main menu.

<img src="screenshots/menu.jpg" alt="DOOM button in the Geometry Dash menu" width="100%">

## Title screen

<img src="screenshots/title.jpg" alt="Doom title screen with touch controls" width="100%">

## Gameplay

<img src="screenshots/gameplay.jpg" alt="Doom gameplay inside Geometry Dash" width="100%">

## Features

- Native engine based on [doomgeneric](https://github.com/ozkl/doomgeneric), no emulator
- Floating analog stick and swipe-to-turn, including while firing
- Sound effects and music
- Weapon switching arrows
- Saving and loading through the Doom menu

## Controls

| Action | Touch | Keyboard |
|---|---|---|
| Move / strafe | Left stick (push to the edge to run) | W A S D |
| Turn | Swipe left or right | Left / Right arrows |
| Fire | FIRE | Ctrl |
| Use / open | USE | Space or E |
| Switch weapon | Green arrows | 1–7 |
| Menu | MENU | Esc |
| Confirm | OK / Y | Enter / Y |
| Close Doom | X | X button on screen |

<details>
<summary><b>Installation</b></summary>

1. Download the `.geode` file from the latest successful run in [Actions](https://github.com/CanavarIT/gdoom/actions).
2. Put it in the Geode mods folder.
   - Android: `Android/media/com.geode.launcher/game/geode/mods/`
   - Windows: `Geometry Dash/geode/mods/`
3. Restart the game.

</details>

<details>
<summary><b>Building from source</b></summary>

Put the shareware `doom1.wad` into `resources/`, then run:

```bash
geode build -p android64   # Android
geode build                # Windows
```

Or push to GitHub and let Actions build it.

</details>

<details>
<summary><b>Saving and loading</b></summary>

Open **MENU → Save Game**, pick a slot and press **OK**. An empty slot gets a name automatically; press **OK** again to save. Use **MENU → Load Game** to load.

</details>

> [!NOTE]
> The Windows build is experimental and has not been tested in game.

## License

Doom and doomgeneric are distributed under the GPLv2. Doom is a trademark of id Software. This is an unofficial fan project, not affiliated with id Software or RobTop Games.
