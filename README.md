# Wolfenstein 3D Online Co-op

Two-player co-op for **Wolfenstein 3D** and **Spear of Destiny** (including
the mission packs *Return to Danger* and *Ultimate Challenge*), based on
**SplitWolf**, a Wolf4SDL fork with local split-screen multiplayer.

- **Split-screen on one PC** – one player on the keyboard, others on
  gamepads, side by side (2-4 players).
- **Internet co-op (two PCs, peer to peer)** – no Hamachi or other VPN
  tool: the game connects the two PCs itself (UDP hole punching with a
  copy-paste code shown in the game window). Shared pause, saves, an
  overlay map, automatic resync if the games ever differ. Details:
  [docs/NETPLAY.md](docs/NETPLAY.md).
- **Launcher** – one window to pick the game (Wolfenstein 3D, Spear of
  Destiny, the mission packs, data-only mods), split screen / host / join,
  level, difficulty and co-op balance rules, and a one-click "Continue".
- **Mods and maps** – "Add a mod" takes a mod's zip, checks every part
  against the base game and reports what works; "Add a map" puts single
  maps into a "My maps" collection (`tools/wolfmod`). Guide for map makers:
  `tools/launcher/HARITA-REHBERI.txt`.
- **Map editor** – in the game's own look (palette, font, walls, sprites):
  paint walls, doors, floors, objects and enemies, walk through the map in
  3D, check it for co-op problems (where players 2-4 start, room at the
  exit, enemy copies) and start a split-screen test (`tools/editor`).

**This repository contains no game data.** You need your own copy of
Wolfenstein 3D and/or Spear of Destiny (Steam or GOG versions work).

Looking for the *Project: Weltuntergang* mod in co-op? That is a separate
repository built on the same code:
[EdizUcar35/weltuntergang-coop](https://github.com/EdizUcar35/weltuntergang-coop).

## Status

| Feature | State |
|---|---|
| Wolfenstein 3D episodes 1–6, split-screen co-op | works |
| Spear of Destiny + mission packs 2 and 3, split-screen co-op | works |
| Keyboard + gamepad (PS4/PS5 and anything in `gamecontrollerdb.txt`) | works |
| Deterministic game logic for lockstep netplay (state hash identical on replays) | done |
| Network input format, local-only view per PC | done |
| UDP transport, host/join, join code without VPN | works (played over the internet) |
| Co-op balance profiles (enemy/boss HP, dropped ammo, extra enemies), weapons stay, team exit | works |
| Launcher (Windows) with game list, mission packs, mods folder, Continue | works |
| Adaptive input delay during an online session | done |
| Mod import with compatibility report, single-map collection | new |
| Map editor with 3D preview, co-op check and test button | new |

## Quick start

1. Build the `.exe` files (see [docs/INSTALL.md](docs/INSTALL.md)) or take
   them from a release.
2. Lay out the folder like this (game data from your own copy):

   ```
   Wolf3D-Coop\
     Wolf3D-Coop.exe             launcher (tools/build-launcher.sh)
     games\wolf3d\               game.ini (tools/launcher/games/wolf3d),
                                 splitwolf-*.exe, wolfmod.exe, splitwolf-editor.exe,
                                 SDL2.dll, SDL2_mixer.dll,
                                 gamecontrollerdb.txt, lwmp\, *.WL6, *.SOD,
                                 *.SD2, *.SD3
     mods\<name>\                data-only mods (optional)
   ```
3. Start `Wolf3D-Coop.exe`. Without the launcher, the scripts in
   [`play/`](play/) start the games directly.

## Repository layout

| Path | What it is |
|---|---|
| `splitwolf/` | SplitWolf source with the co-op and netplay changes |
| `tools/` | Build scripts (Windows cross-compile, Linux test build, launcher) |
| `tools/launcher/` | Launcher source, its `game.ini`, readme and map guide |
| `tools/wolfmod/` | Mod and map import tool, data file readers/writers |
| `tools/editor/` | Map editor (SDL), its 3D preview and co-op checks |
| `play/` | Start scripts for Windows |
| `docs/` | Install guide and netplay design |

This repository is generated from
[weltuntergang-coop](https://github.com/EdizUcar35/weltuntergang-coop)
(`tools/export-vanilla.sh`), which holds the same engine plus the
Weltuntergang code under `#ifdef WELT`. Changes to the engine are made there
and exported here, so both stay in sync.

## Credits

- **id Software** – Wolfenstein 3D, Spear of Destiny and their released source code.
- **Ripper and contributors** – Wolf4SDL.
- **linuxwolf** – SplitWolf (https://bitbucket.org/linuxwolf6/splitwolf).
- **Ediz Uçar** – this project: project lead, testing.

## How this was made

This project was developed with AI assistance. Ediz Uçar directed it and
tested the builds; the code, tools and documentation were written with Claude
(Anthropic) as the coding assistant; commits authored or co-authored by
"Claude" contain AI-written code. Expect rough edges and please open an issue if you find one.

## Legal

The engine code is SplitWolf / Wolf4SDL and stays under the licences shipped
in `splitwolf/` (`license-id.txt`, `license-mame.txt`). Wolfenstein 3D and
Spear of Destiny are trademarks of their owners. This repository holds no
game data, only code that reads it. It is a non-commercial fan project.
