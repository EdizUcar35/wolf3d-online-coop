# Install and build guide

## 1. What you need

| Item | Where it comes from |
|---|---|
| Wolfenstein 3D (v1.4, files `*.WL6`) | your own copy (Steam, GOG, original release) |
| Spear of Destiny (`*.SOD`), mission packs (`*.SD2`, `*.SD3`) | your own copy (optional) |
| SplitWolf's `lwmp` folder and `gamecontrollerdb.txt` | SplitWolf release |
| `SDL2.dll`, `SDL2_mixer.dll` (32-bit) | SDL 2.30 and SDL_mixer 2.8 mingw packages (the build script fetches them) |
| `splitwolf-wolf3d.exe`, `splitwolf-sod.exe`, `splitwolf-sodmp.exe` | build them (section 3) |

## 2. Folder layout for playing

```
Wolf3D-Online-Coop\
  splitwolf-wolf3d.exe
  splitwolf-sod.exe
  splitwolf-sodmp.exe
  SDL2.dll
  SDL2_mixer.dll
  gamecontrollerdb.txt
  lwmp\                                  (from SplitWolf)
  AUDIOHED.WL6  AUDIOT.WL6  GAMEMAPS.WL6  MAPHEAD.WL6
  VGADICT.WL6   VGAGRAPH.WL6  VGAHEAD.WL6  VSWAP.WL6
  *.SOD  VSWAP.SD2  GAMEMAPS.SD2 ...     (optional, Spear of Destiny)
  1-Wolf3D-Coop.bat ... 4-SoD-Mission3-Coop.bat   (from play/)
```

Useful options:

| Option | Effect |
|---|---|
| `--split 2` | two players |
| `--splitlayout 2x1` | side by side (`1x2` = top and bottom) |
| `--res 640 400` | window size; any multiple of 320x200 works |
| `--mission 2` / `--mission 3` | Spear of Destiny mission packs (`splitwolf-sodmp.exe`) |
| `--windowed` | window instead of full screen |

Controls: player 1 uses the keyboard (arrows, Ctrl fire, Space use, 1-4
weapons), player 2 a gamepad (any controller in `gamecontrollerdb.txt`,
PS4/PS5 tested).

## 3. Building

The Windows build is a cross-compile with zig, so it works from Linux, macOS
or WSL. No Visual Studio needed.

```bash
pip install ziglang
git clone https://github.com/EdizUcar35/wolf3d-online-coop
cd wolf3d-online-coop
tools/build-win.sh VERSION_WOLF3D   splitwolf-wolf3d
tools/build-win.sh VERSION_SPEAR    splitwolf-sod
tools/build-win.sh VERSION_SPEAR_MP splitwolf-sodmp
# -> build/*.exe, build/SDL2.dll, build/SDL2_mixer.dll
```

The script downloads the SDL2 / SDL2_mixer mingw development packages into
`~/.cache/splitwolf-sdk` on first run.

### Linux test build

`tools/build-linux-test.sh VERSION_WOLF3D w3d-test` builds a native binary
with `-DSW_TEST -DNET_TEST`. It needs `g++`, `pip install pysdl2-dll` and SDL2
headers in `$SDLINC`. The test build can run headless:

```bash
cd <folder with the .WL6 files>
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
SW_SHOT=/tmp/shot.bmp SW_SHOT_MS=5000 \
  /path/to/build/w3d-test --tedlevel 0 --nowait --split 2 \
  --splitlayout 2x1 --res 640 400 --nosound --windowed
```

| Variable | Effect |
|---|---|
| `SW_SHOT=file.bmp` | save one frame and quit |
| `SW_SHOT_MS` / `SW_FRAMES` | when to save it |
| `SW_KEYS="ms:keycode,..."` | press keys (SDL keycodes) at given times |
| `NETT_MODE=record\|replay`, `NETT_FILE`, `NETT_HASH` | determinism test, see [NETPLAY.md](NETPLAY.md) |

`--tedlevel N` is the level index: (episode − 1) × 10 + floor − 1.
