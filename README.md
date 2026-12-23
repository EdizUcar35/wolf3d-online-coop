# Wolfenstein 3D Online Co-op

Two-player co-op for **Wolfenstein 3D** and **Spear of Destiny** (including
the mission packs *Return to Danger* and *Ultimate Challenge*), based on
**SplitWolf**, a Wolf4SDL fork with local split-screen multiplayer.

- **Split-screen on one PC** – works now. One player on the keyboard, one on
  a gamepad, side by side.
- **Internet co-op (two PCs, peer to peer)** – in development. No Hamachi or
  other VPN tool will be needed: the game will connect the two PCs itself
  (UDP hole punching with a copy-paste join code). Progress:
  [docs/NETPLAY.md](docs/NETPLAY.md).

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
| UDP transport, host/join, join code without VPN | in development |

## Quick start (split-screen)

1. Build the `.exe` files or take them from a release (see
   [docs/INSTALL.md](docs/INSTALL.md)).
2. Put them in one folder with your game data files, SplitWolf's `lwmp`
   folder, `SDL2.dll`, `SDL2_mixer.dll` and `gamecontrollerdb.txt`.
3. Start one of the `.bat` files from [`play/`](play/):

   | File | Game |
   |---|---|
   | `1-Wolf3D-Coop.bat` | Wolfenstein 3D |
   | `2-SoD-Coop.bat` | Spear of Destiny |
   | `3-SoD-Mission2-Coop.bat` | Return to Danger |
   | `4-SoD-Mission3-Coop.bat` | Ultimate Challenge |

## Repository layout

| Path | What it is |
|---|---|
| `splitwolf/` | SplitWolf source with the co-op and netplay changes |
| `tools/` | Build scripts (Windows cross-compile, Linux test build) |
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
