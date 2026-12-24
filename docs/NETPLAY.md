# Netplay

Goal: two (later more) players on different PCs and different networks, each
with their own full screen, playing the same SplitWolf game in sync. No
Hamachi / ZeroTier needed. The same code serves both repositories:
[wolf3d-online-coop](https://github.com/EdizUcar35/wolf3d-online-coop)
(Wolfenstein 3D, Spear of Destiny) and
[weltuntergang-coop](https://github.com/EdizUcar35/weltuntergang-coop)
(the Project: Weltuntergang port, whose extras sit in `#ifdef WELT` blocks).

## Model: deterministic lockstep

Every machine runs the whole game. Each frame, every player's input (turn,
move, 20 buttons – about 6 bytes) is sent to the others; a frame is only
simulated when the inputs of all players for it have arrived. Same inputs +
deterministic game = same game everywhere. This is how Doom and ECWolf do it.
SplitWolf is a good base: it already simulates all players in one process with
per-player input and state (`_mp` variables).

## Steps

| # | Step | State |
|---|---|---|
| 1 | Determinism harness: fixed tics, recorded inputs, per-frame state hash (`lw_nettest.cpp`) | **done** |
| 2 | Fix what the harness finds | **done** for normal play (see below) |
| 3 | Network input format `NetCmd` (`lw_netcmd.h`, 8 bytes per player per frame); Weltuntergang keys 5/6 travel inside it | **done** |
| 4 | Same internal render size on every machine, window shows only the local view (`lwNetView`, test option `--netview N`) | **done** |
| 5 | UDP transport (`lw_net.cpp`, own small protocol over `lw_netsock.cpp`), host/join, input delay from the round trip, every packet repeats unconfirmed inputs, hash check every 35 frames, automatic resync, `net-log.txt` | **done** (played over the internet; local tests in sync with 15 % packet loss) |
| 6 | Session control: same exe + data hash + options, host starts the level, shared spawn seed, game over returns to the lobby | todo |
| 7 | Internet without a VPN: STUN + UDP hole punching with a copy-paste join code (`--netcode`, `--peer`); UPnP port mapping; optional relay server for CGNAT | **code + hole punching: test version**; UPnP / relay todo |
| 8 | 70 Hz, full screen with 4:3 aspect ("sharp bilinear" scaling), normal-size status bar, sounds heard from the local player, shared pause with a per-player settings menu, connection screen in the game window, launcher | **done** |

## Connecting across networks without Hamachi

1. **Direct:** the host's router forwards one UDP port (manually, or
   automatically through UPnP with miniupnpc). The friend joins by IP.
2. **Hole punching (no server of our own):** each game asks a public STUN
   server for its public IP:port, shows it as a short join code, the players
   swap codes (any messenger) and both start sending packets to each other at
   once. This works behind most home routers.
3. **Relay (fallback):** behind carrier-grade NAT or symmetric NAT hole
   punching fails; a tiny relay server (a free VPS is enough) forwards the
   ~2 KB/s of input traffic.

## Step 1 results (harness)

Linux test build only (`-DNET_TEST`):

```bash
NETT_MODE=record NETT_FILE=in.bin NETT_HASH=a.txt NETT_FRAMES=8000 ./test-build --tedlevel 0 ...
NETT_MODE=replay NETT_FILE=in.bin NETT_HASH=b.txt NETT_FRAMES=8000 ./test-build --tedlevel 0 ...
cmp a.txt b.txt
```

Random inputs drive both players; each line of the hash file is an FNV-1a hash
of the game state after one frame (players, every actor, statics, doors, RNG
index). `NETT_DUMP=<frame> NETT_DUMPFILE=f` writes that frame's state as text
for diffing.

Found and fixed so far:

- **SplitWolf seeded its random tank/MG42 placement from the clock**
  (`std::srand(time(0))`). Now `lwSpawnSeed` (shared by the host) decides it.
  In Weltuntergang these SplitWolf extras are switched off entirely – they are
  not part of Kuki's mod (the red tank seen on E1F9 was one of them).
- **Loops that time themselves** (`Died()` death spin, etc.) used real time.
  In lockstep `CalcTics` returns a fixed step.

Result: same inputs + same settings → identical hashes on every test level
(Weltuntergang E1F1, E1F9, E3F1, E4F4, E5F5, E6F10 and Wolfenstein 3D levels;
up to 8000 frames, deaths and respawns included).

- **Game logic depends on the rendered view.** Hitscan (`GunAttack` uses
  `visflags`) and pickups (`GetBonus` runs from the renderer) depend on view
  size and layout; replays at another resolution diverge. Solved by step 4:
  every machine renders all views with the same layout and resolution (for
  two players `--splitlayout 2x1 --res 1280 400`, i.e. 640x400 per player)
  and the window shows only its own player. Test: recording with
  `--netview 1` and replaying with `--netview 2` gives identical hashes.
- **Weltuntergang only: keys 5/6 read the keyboard inside the game logic.** They
  are now polled with the other inputs (`weltslotkeys`) and carried in the
  net command. New buttons could not be added to the button list because
  the config file stores it with a fixed size.
- Game over leaves the play loop into menus and title demos that run on the
  wall clock; in netplay it will end the session instead.

## How to run

The launcher (`Wolf3D-Coop.exe`, `tools/launcher/`) is the easy way: pick
the game, "online: host" or "online: join", the level and the co-op rules,
Play. By hand:

```
splitwolf-wolf3d.exe --host --tedlevel 0 --normal [--coop balanced]
splitwolf-wolf3d.exe --join
```

Both open the connection screen in the game window: this PC's code (public
ip:port from STUN, asked on the game's own UDP port, also copied to the
clipboard) and a box for the other player's code (type it or paste it with
Ctrl+V, Enter; a wrong code can be corrected and entered again). The host
does not always need the other code: on open NATs the joining PC's first
packet is enough. The code must come from the running game: many routers
give every new socket a new public port, so a code taken by another program
goes stale. On a LAN or with a forwarded port, give addresses directly:
`--host --peer 192.168.1.20` / `--join 192.168.1.7` (no connection screen).
`--netcode` only prints a code and a NAT check.

Netplay always runs two players with the 2x1 layout at 1280x400
internally; each window shows its own player. F10 leaves. Options:
`--netport N` (own UDP port, default 41500), `--netdelay N` (input delay in
frames), `--loadslot N` (host: start from netplay save N). Errors are shown
in a message box and written to `last-error.txt` (the launcher starts the
game without a console).

## Resync

Every 35 frames both PCs compare a hash of the game state. When they differ,
the side that notices puts a "resync" bit into its next input. At the end of
the frame that input belongs to, both games stop (the same frame on both),
the host saves its game into `net-resync.sav` (plus the few things a save
does not hold: play state, spear flag, who finished the level), the other
PC fetches the file in 1 KB pieces, and both load it, so both continue from
identical states; pointers and counters a save does not keep are reset the
same way on both. Hashes from before the resync are ignored, and a request
that left before the resync was done does not start a second one (requests
in the `delay + 1` frames after it are dropped on both sides). Four resyncs
within a minute end the session with a message. Test builds:
`NETT_DESYNC=<frame>` spoils one PC's state at that frame; the hashes match
again from the resync on (Wolfenstein 3D, Spear of Destiny, Weltuntergang,
also with 10 % packet loss).

## In a session

- 70 frames per second (one tic per frame); the input delay follows the
  connection (see below).
- ESC / gamepad Start / Pause travel in the input like any button, so both
  games pause at the same frame. Whoever pressed it gets the menu (sound and
  control settings; new/load/save game, view size and end game are off);
  the other side sees "Player N is in the menu" and may open its own menu
  with ESC. The game goes on when both are back. ESC in the main menu goes
  back to the game instead of asking to quit.
- Each window shows its own player, at 4:3 like a DOS monitor (`--noaspect`
  for 16:10), scaled with whole-number nearest scaling followed by a smooth
  fit to the window. Alt+Enter toggles full screen; the window starts
  windowed while connecting and goes full screen when the game starts.
- Sounds are heard from the local player: positional sounds are placed
  relative to that player only, and sounds without a position that belong
  to the other player (their gun, pickups, pain) come from where they are.
- Things fixed for determinism along the way: the face animation no longer
  checks which sound is playing (it uses the shared random numbers), the
  quit question in the menu no longer uses them.

## Co-op rules, map and saves (both repositories)

- Balance profiles (`lw_coop.cpp`, `--coop classic|light|balanced|hard`,
  chosen by the host and sent to the other PC), per extra player:

  | profile | enemy HP | boss HP | dropped ammo | standing enemies |
  |---|---|---|---|---|
  | classic (SplitWolf) | +0 % | +75 % | +0 % | +100 % |
  | light | +25 % | +100 % | +25 % | +115 % |
  | balanced (default) | +50 % | +150 % | +50 % | +130 % |
  | hard | +100 % | +200 % | +100 % | +150 % |

  "Standing enemies +130 %" = SplitWolf's one copy next to every standing
  enemy plus a 30 % chance of a second; which enemies get the extra copy
  comes from a hash of the map spot, the same on every PC and every replay.
- `--weaponstay 1`: machine guns, chain guns (and Weltuntergang's rifle)
  stay on the floor; every player can take each one once (a per-player bit
  in the static object's flags, so saves keep it). `--teamexit 1`: the exit
  switch only works when every living player is within 5 tiles of it;
  otherwise "WAIT FOR P2 AT THE EXIT" shows for the one who pressed it and
  "P1 IS WAITING AT THE EXIT" for the others. Both are on by default except
  in the classic profile. Test builds: `NETT_EXITTEST=<frame>` checks it.
- Lives: one counter for the whole team, 3 to start (1UPs add to it; no
  more infinite lives in co-op). Whoever dies while it is at 0 ends the
  level for everybody: it restarts, counter back to 3. (Weltuntergang keeps
  its own rule: 3 each, game over.)
- Keys are shared: whoever picks one up, everybody has it; nobody loses
  keys by dying (respawning players keep them).
- Overlay map (`lw_overlay.cpp`) in the top right of each view: explored
  rooms (SplitWolf's minimap reveal data), players as arrows, keys on the
  floor, and the other players' health and ammo. Doors are drawn in the
  colour of the game's door texture, locked doors in their key's colour,
  the exit (elevator door and switch) green. Tab (gamepad Back) cycles
  each player's map small -> large -> off; with 3 players in split screen
  the free quarter shows a team map. H shows unpushed secret walls in
  explored rooms (accessibility). Both local.
- Damage and pickup flashes only show for your own player in netplay.
- No vsync in netplay (70 Hz on a 60 Hz screen made both games stutter);
  after a wait for the other player the game carries on instead of running
  frames back to back. `net-log.txt` gets a line every 10 s with waits and
  round-trip time.
- Saves: "Save Game" in the pause menu writes the save on both PCs
  (`netgame0`-`netgame9`, kept apart from split-screen saves because the
  view layout is stored in them). The host can start from a save
  (`--loadslot N`); the joining PC receives the host's file before the
  session starts, so both load the same bytes.
- Fixed in SplitWolf's loader: with two or more players the first player's
  list link came from the file, so a save loaded in a new run crashed; on
  64-bit builds only one of the two links was skipped for other actors.

## Input delay and mouse

- Before the first frame the host pings the other PC ten times and picks
  the starting input delay from the median round trip: (rtt/2 + 12 ms)
  rounded up to frames, plus one, between 2 and 12 frames.
- During the session each PC adjusts its own delay (protocol 5). A side
  that captures its input N frames ahead simply repeats or drops one input
  when N changes, so the two sides need not agree on a number. Each PC
  keeps a smoothed round trip (from the acks of its inputs, mean and
  deviation) and counts how often it had to wait for the other side; that
  count travels in every input packet. Once a second: the delay goes up by
  one frame when the other side waited three or more times in the last
  second (then that delay is the floor for a minute) or when the round trip
  asks for more; it goes down by one only after ten quiet seconds, when the
  round trip plus a 12 ms margin still fits and the floor allows it.
  Every change is written to `net-log.txt` with the reason. The resync
  ignore window uses the largest delay (12 frames).
- `--netdelay N` on the host fixes the delay and turns the adjustment off.
  Test builds: `NETT_LAG=<ms>` and `NETT_JITTER=<ms>` hold back outgoing
  packets (60 ms + 20 ms jitter: 2 -> 8 frames in a few seconds, then no
  waits; 10 % loss: 2 -> 3).
- Mouse look uses SDL's relative mouse mode (raw movement) instead of
  reading the pointer and warping it back to the middle of the window; the
  "middle" was wrong whenever the window was not the size of the game
  screen, which made turning jerky in netplay and full screen. The
  remainder of the sensitivity division is kept from frame to frame.
