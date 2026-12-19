# Quake III Arena — vanilla reference

## Purpose

This directory is a **reference copy of the original Quake III Arena (1999; GPL source release of
1.32b, 2005)**. Use it to check how the original game does things, and how it looks and behaves:
engine, renderer, shaders, game logic (weapons, items, movement, bots), cgame (HUD, effects,
prediction), the q3_ui menus, networking, file formats. Its value depends on it staying vanilla:

- **Do not "improve" the engine or the game code.** No gameplay or bug fixes, no renderer upgrades,
  no new features, no modernised defaults. Answer "how does Quake III do X" from the code as id wrote it.
- The only acceptable changes are those needed to compile and run on modern macOS and Linux:
  platform layer, 64-bit correctness, compiler fixes. Keep them minimal and comment them
  (`// SDL port: ...`). Add any new deviation to the list below.
- When you cite behavior, cite file and function (e.g. `Quake-III-Arena/code/game/g_weapon.c:weapon_railgun_fire`).

## Layout

```
quake3/
  Makefile           make / make data / make run / make clean  (wraps Quake-III-Arena/Makefile.sdl)
  run.sh             starts ./quake3 (builds first if missing); extra args are passed through
  tools/agentshot.py automation: place player, screenshot, fps/render stats (see Agent tooling)
  .github/workflows/build.yml  CI: compile on Linux (gcc, clang, x86_64 + aarch64) and macOS; no game data
  quake3             built engine executable (renderer, client, server, botlib in one binary)
  baseq3/            game data: local only, git-ignored, NEVER commit or publish
    pak0-6.pk3       id's paks (copied by make data; pak names lowercased)
    vm-gpl.pk3       built: the game QVMs compiled from this source (see Game modules)
    q3key            your CD key file, if your install has one (private)
    q3config.cfg     written by the game (your settings)
    agent/           scratch cfgs and home dir of tools/agentshot.py
  missionpack/       Team Arena's data (pak0-pak3.pk3 from make data), local only like baseq3/
    vm-gpl.pk3       built: Team Arena's qagame QVM compiled from this source (see Game modules)
  Quake-III-Arena/   source of https://github.com/id-Software/Quake-III-Arena (commit dbe4ddb) + SDL2 port
    Makefile.sdl     build file for this port (detects Darwin/Linux); output in Quake-III-Arena/build-darwin/
                     or build-linux/ (engine objects, lcc/q3asm tools, QVM assembly, vm-gpl.pk3)
    code/sdl/        new SDL2 platform layer (macOS and Linux) and agent commands (all new code lives here)
    code/client/ server/ qcommon/ renderer/ botlib/   engine
    code/game/ cgame/ q3_ui/   game modules (qagame, cgame, ui), built as QVMs
    code/ui/         Team Arena's menu code: reference only, NOT built (its ui_syscalls.asm is used)
    code/unix/       id's Linux platform layer (reference; unix_shared.c, unix_net.c and, on Linux,
                     linux_common.c are compiled; unix_main.c was the starting point of sdl/sys_sdl.c)
    code/win32/ macosx/ null/ splines/ jpeg-6/ bspc/   id's other platform layers, libraries, tools
    lcc/ q3asm/      id's QVM compiler (lcc with a bytecode back end) and assembler: built for the host
    q3map/ q3radiant/ common/ libs/   map compiler and editor: reference only, NOT built
```

## Game data (never committed)

The repository contains **source code only**. Paks, the CD key, the built binaries and everything
the game writes (q3config.cfg, demos, screenshots, logs) are git-ignored (`.gitignore` ignores the
whole top-level `baseq3/`, `*.pk3`, `q3key`). Never add them, not even with `git add -f`. Check
`git status` before committing. To set up a checkout from your own install:

```
make data                          # GAMEDIR defaults to ~/Games/Quake 3
make data GAMEDIR="/path/to/Quake 3"
```

This copies `baseq3/*.pk3` (as lowercase names) and `q3key`. On this machine the original install
is `~/Games/Quake 3`: a Windows 1.32 install whose `baseq3` has pak0-pak6 (no pak7/pak8 from the
1.32 point release; not needed, the QVMs are built from source). Its `q3key` holds no key, so the
main menu would open with the vanilla CD key prompt; this port defaults `ui_cdkeychecked` to 1, so
it is skipped (`+set ui_cdkeychecked 0` brings it back; press Accept with the field empty).

Without the full game (e.g. in the cloud or CI) there is nothing to run: the freely
redistributable Quake III Arena demo uses another game directory and an older protocol and is not
supported. CI only compiles.

## Build and run

macOS: Homebrew `sdl2` (and `pkg-config`; zlib is in the SDK). Linux (Debian/Ubuntu; x86_64 and
aarch64, gcc or clang):

```
sudo apt install build-essential libsdl2-dev zlib1g-dev libgl-dev zip
```

```
make                                   # build ./quake3, baseq3/vm-gpl.pk3 and missionpack/vm-gpl.pk3
make CC=gcc CXX=g++                    # pick the compiler (Linux: gcc or clang)
make run                               # build if needed, then play (fails if baseq3/pak0.pk3 is missing)
make run ARGS="+set r_fullscreen 0 +map q3dm17"
./run.sh +set r_mode -1 +set r_customwidth 1920 +set r_customheight 1080
```

- Defaults are vanilla: `r_mode 3` (640x480) **fullscreen**. On a display without a 640x480 mode
  SDL picks the closest one (e.g. 960x600) and the renderer uses that size. Cmd/Alt+Enter toggles
  fullscreen (`r_fullscreen` + `vid_restart`), Cmd+Q quits (macOS), the key left of "1" opens the console.
- Windowed mode renders darker: `tr_image.c:R_SetColorMappings` never uses overbright lighting in a
  window (vanilla). Fullscreen uses hardware gamma (`r_gamma`, `r_overBrightBits 1`), which changes
  the display's gamma ramp while the game runs; macOS restores it when the game exits.
- `baseq3/q3config.cfg` is written whenever an archived cvar changes (vanilla:
  `common.c:Com_WriteConfiguration` runs every frame). Delete it to get the defaults back, or start
  with `+safe` to ignore it once.
- Bots: `addbot sarge 3` (or the Skirmish menu). They need the `.aas` files from the paks.
- Demos: `demo four` plays `demos/four.dm_66` from pak6; `timedemo 1` first to benchmark. The
  older `.dm3` / `.dm_48` demos in the paks are other protocols and won't play (vanilla 1.32 plays
  protocols 66-68). `record name` writes `baseq3/demos/name.dm_68`.

## Game modules (QVMs)

The engine runs qagame, cgame and ui as QVM bytecode. `vm_game`/`vm_cgame`/`vm_ui` default to 2
(compiled), but there is no QVM compiler for x86_64/arm64, so `qcommon/vm.c:VM_Create` falls back
to the interpreter (`vm_interpreted.c`). Native modules (`vm_* 0`) are not supported on 64-bit
hosts (the syscall ABI passes pointers as `int`); `Sys_LoadDll` refuses and the QVM is used.

`Makefile.sdl` builds id's lcc (`lcc/`: driver `q3lcc`, `q3cpp`, `q3rcc` with the bytecode
target) and `q3asm` for the host, compiles `code/game`, `code/cgame` and `code/q3_ui` exactly as
id's `game.q3asm`/`cgame.q3asm`/`q3_ui.q3asm` lists say (cgame with `-DCGAME`), and packs
`vm/qagame.qvm`, `vm/cgame.qvm`, `vm/ui.qvm` and their `.map` symbol files into
`baseq3/vm-gpl.pk3`. That name sorts after `pak0-pak8.pk3`, so these QVMs override the ones in
id's paks: what runs is the code in this repository. Edit game code, run `make`, and the next start
uses it. The `.map` files give `vmprofile`/`vminfo` symbol names.

Team Arena: `make` also compiles `code/game` as id's `game_ta.q3asm`/`game_ta.sh` say
(`-DMISSIONPACK`, `code/ui` headers) into `missionpack/vm-gpl.pk3`, which sorts after Team Arena's
`pak0-pak3.pk3` the same way, so `+set fs_game missionpack` runs this source's qagame (with
`agent_ents`). Only qagame: Team Arena's cgame and ui still come from its paks. `make data` copies
`<GAMEDIR>/missionpack/*.pk3` when the install has them.

## Agent tooling

Use this to look at how the original game renders a place, or to measure it.
`screencapture` does not work from the agent sandbox, so always use these tools.
The interface is the same as in the Quake 1 and Quake 2 references (`../quake`, `../quake2`).

### tools/agentshot.py (start here)

```
tools/agentshot.py --map q3dm17 --out /tmp/q3/q3dm17
tools/agentshot.py --map q3dm17 --pos 488 -968 352 --angles 10 45 0 --weapon railgun \
    --pause --bench 120 --out /tmp/q3/shot
tools/agentshot.py --map q3dm1 --width 1280 --height 720 --nohud --cmd "cg_drawGun 0" --out /tmp/q3/x
tools/agentshot.py --map q3dm6 --bots 3 --settle 600 --out /tmp/q3/fight
tools/agentshot.py --demo four --out /tmp/q3/four       # timedemo fps + a capture during the demo
tools/agentshot.py --map q3dm6 --bots 2 --fixed --ents 0,5 --ents-filter player --shot-at 5 --out /tmp/q3/e
    # /tmp/q3/e.ents.0.json and /tmp/q3/e.ents.5.json (seconds since the map started); repeats exactly
tools/agentshot.py --game missionpack --map mpteam1 --out /tmp/q3/ta   # Team Arena (or a mod) beside baseq3
```

The script runs a hidden window (`--show` to see it) with sound off (`--sound` turns it on), with
`+safe` (your q3config.cfg is not read) and `fs_homepath` = `baseq3/agent/home` (the cvars it sets
are not saved into your config). It loads the map with `devmap` (cheats on), waits until the first
snapshot is in, the 3D view is drawn and no menu or console is up, then:

1. enables god and notarget (`--no-god`, `--no-notarget` to skip)
2. gives the weapon and ammo (`give <item>`, `give ammo`), then selects it (`weapon N`);
   adds `--bots` bots (`addbot <name> <--skill>`)
3. runs `setpos`, then any `--cmd` lines
4. waits `--settle` frames (default 150: the weapon switch and the weapon name overlay)
5. runs `setpos` again and, with `--pause`, freezes the world 3 frames later (`agent_pause 1`)
6. measures `--bench` frames (default 60), captures the screenshot, and quits

Outputs: `<out>.png` (native engine resolution, gamma corrected like the `screenshot` command),
`<out>.json` and `<out>.log` (engine output). The JSON is also printed to stdout. Exit code 0 means
success. A run takes about 3-4 s.

- Weapons: `gauntlet machinegun shotgun grenadelauncher rocketlauncher lightning railgun plasmagun bfg`,
  the weapon numbers `1`–`9`, `mg sg gl rl lg rg pg`, or the item name (`"Rocket Launcher"`).
- Other options: `--width/--height` (default 640x480, any size via `r_mode -1`), `--fov` (`cg_fov`),
  `--nohud` (`cg_draw2D 0`), `--gametype` (`g_gametype`), `--maxfps` (`com_maxfps`), `--windowed`,
  `--timeout`, `--game` (`fs_game`: Team Arena's `missionpack` or a mod; it runs that folder's own
  QVMs: Team Arena's qagame is built from this source, see Game modules; a mod's own qagame gets
  the engine's `agent_ents`, below).
- Headless Linux (no `DISPLAY`/`WAYLAND_DISPLAY`, e.g. a cloud container with no GPU): the tool runs
  the engine under `xvfb-run` by itself, and Mesa's llvmpipe renders on the CPU (packages
  `xvfb xauth libgl1-mesa-dri`). The JSON's `state.gl_renderer` says `llvmpipe`.
- Observing outcomes (numbers, not pictures):
  - `--ents T[,T...]`: at each game time T (seconds since the map started:
    `level.time - level.startTime`; the first sample of a map reads about 0.4, after the server's
    settle frames) write `<out>.ents.<T>.json` (the `agent_ents` format below; T printed with `%g`).
    `--ents-filter PREFIX` keeps only classnames starting with PREFIX (`player` for the players
    and bots, `item_`, `weapon_`, `func_`). The run quits once the last dump is written; the result
    JSON lists them under `ents`. Not with `--pause` (a paused world's clock stops).
  - `--shot-at T`: take the screenshot at game time T with the world running (instead of after the
    bench). Not with `--pause`.
  - `--fixed [MS]`: every engine frame advances the clock by exactly MS milliseconds (default 10;
    `-agentstep MS` below, `com_maxfps` 1000/MS), so a run repeats: same inputs, same dumps, same
    picture, bots included (checked on q3dm6 with two bots, two runs). Without it the frame times
    and the game's random seed follow the wall clock and runs differ. The game then runs faster
    than real time, so the bench numbers mean nothing. The result JSON gets `agentstep_ms`.
  - The server runs at `sv_fps` 20: game time moves in 50 ms steps.
- Captures look like the fullscreen game: the hidden window is created with `r_fullscreen 1`, so the
  renderer uses overbright lighting and the capture is gamma corrected the way
  `tr_init.c:RB_TakeScreenshot` does it. `--windowed` (and `--show`) renders like a window: darker.
- `--pos` is the player **origin**; the eye is origin + 26 z when standing (`DEFAULT_VIEWHEIGHT`;
  `state.eye` in the JSON is the actual view origin of the last frame).
- `--angles` is pitch yaw roll in degrees: pitch > 0 looks **down**, yaw 0 = +X, 90 = +Y.
  Angles go through `ANGLE2SHORT` (360/65536 degrees), so they come back almost exact (9.998 for 10).
- Find coordinates with `getpos` (or the vanilla cgame command `viewpos`) in the console, or read
  `state.setpos` from a previous run's JSON: it is a ready-to-paste `setpos` line. One spawn point of
  q3dm17 is `488 -968 352`, yaw 90. A point outside the map shows up as `view_cluster` -1.
- q3dm17's sky is plain black (`textures/skies/blacksky` has no sky box): right after loading,
  the not-redrawn sky shows the old back buffer (the loading screen); later frames are black.

JSON fields:
- `bench.fps`: real frame rate. It is **capped by `com_maxfps`** (vanilla 85) in
  `qcommon/common.c:Com_Frame`, which waits whole milliseconds: 1000/85 = 11 ms frames, so 90.9 fps.
  The tool turns vsync off (`r_swapInterval 0`). Use `--maxfps 1000` to measure higher.
- `bench.fps_uncapped`: 1000 / (render_ms + present_ms).
- `bench.render_ms`: `re.BeginFrame` to the buffer swap: the cgame QVM building the scene and 2D
  (interpreted), the renderer front end and back end (CPU time to issue GL commands).
  `bench.backend_ms`: `re.EndFrame` to the swap (the back end, `tr_backend.c`).
  `bench.present_ms`: `SDL_GL_SwapWindow` (the GPU finishes here).
- `bench.per_frame_avg` / `per_frame_max`: the renderer's own counters (what `r_speeds 1/2/4/6` print,
  `tr_cmds.c:R_PerformanceCounters`): `shaders`, `surfaces`, `leafs`, `vertexes`, `triangles`,
  `triangles_total` (all passes), `texture_mb`, the patch/md3 cull counts, dlight and flare counts,
  and the scene contents cgame added (`refentities`, `dlights`, `polys`, `polyverts`), `view_cluster`.
- `state`: the player **in the captured frame** (`agent_capture`'s state file): map, message (level
  name), gametype, origin, eye, angles, `setpos`, velocity, weapon,
  health, armor, ammo (current and per weapon), weapons_owned (bit mask), score, time, paused,
  view leaf/cluster/area/contents, resolution, refdef rect, fov, cg_fov, hud, GL renderer/version.
- `bench_state`: the same fields at the end of the bench (before the screenshot).
- Demo mode writes `{"timedemo": {demo, frames, seconds, fps}, "screenshot", "log"}`.

### Console commands (code/sdl/agent.c; not in vanilla Quake III)

| Command | Effect |
|---|---|
| `setpos x y z [pitch yaw roll]` | Move the local player (needs a local server). Sets the shared `playerState_t` origin, zeroes velocity and the pm timers, toggles `EF_TELEPORT_BIT` (no interpolation), sets `delta_angles` like `g_client.c:SetClientViewAngle`, and relinks the entity. No teleport effect, no telefrag, no push (unlike the vanilla cheat `setviewpos`, which goes through `TeleportPlayer`). |
| `getpos` | Print the current position as a `setpos ...` line. |
| `agent_when_ready <cmds>` | Run `<cmds>` once in the game (first snapshot, 3D view drawn, no menu or console) and `agent_settle` (default 10) more frames have passed. |
| `agent_sleep <frames> <cmds>` | Run `<cmds>` after N rendered frames. Quote multiple commands: `agent_sleep 10 "give railgun; weapon 7"`. |
| `agent_capture <file.png> [state.json]` | Write the next finished frame as a PNG at native resolution (`.bmp` also works); with a second path, also write the state JSON (`{"state": {...}}`) of that same frame. |
| `agent_bench <frames> <file.json>` | Measure the next N frames and write bench + state JSON (also prints a summary line). |
| `agent_info [file.json]` | Write the state JSON (or print to stdout) and print a `setpos` line. |
| `agent_pause [0\|1]` | Freeze the world: sets `cl_paused` (CVAR_ROM, so not settable from the console), which is what the single player menu does; `server/sv_main.c:SV_CheckPaused` stops game frames, `cl_cgame.c` stops the client clock. |
| `agent_loadtimes 0\|1` | GE timing addition. With 1, the first frame drawn in a newly loaded map prints the map's load by stage, in ms: `load: <stage> <ms> ms <count>x` and `load: total`. Stages: `sv.start`, `sv.shutdown` (the client and renderer let go), `sv.fs`, `sv.world` (the collision map), `sv.game` (qagame and its entities), `sv.settle`, `sv.end`, `cl.gamestate`, `cl.downloads`, `cl.renderer`, `cl.sound`, `cl.ui`, `cl.flush`, `cl.load`, `cl.cgvm`, `cg.init`, `cg.cmap`, `cg.sounds`, `cg.world` (the renderer's map), `cg.media` (the rest of cgame's init: models, shaders, players), `frame.first`. Set it before the map loads: `./quake3 +safe +set vid_hidden 1 +set s_initsound 0 +set agent_loadtimes 1 +devmap q3dm17 +agent_when_ready agent_quit`. A demo's load starts at `cl.gamestate`. |
| `agent_key <key>` | Press and release a key (key names as for `bind`: `ESCAPE`, `MOUSE1`, `SPACE`, ...), through the event queue as if typed. |
| `agent_ents <file.json> [prefix]` | Write every in-use game entity (only those whose classname starts with `prefix`, if given) as JSON and print `agent_ents: N entities -> file`. Needs a local game. Read-only. Shape below. With a game module that lacks the agent code (a mod's own qagame), the engine writes the fields it shares with any game instead (`"source": "engine"`, below). |
| `agent_at <seconds> <cmds>` | Run `<cmds>` once the game time (seconds since the map started: `level.time - level.startTime`) reaches `<seconds>`; checked after every engine frame; fires at once if already past. Up to 32 pending, run in the order queued; waits while no local game runs, so it can be queued before the map (`+exec` a cfg of `agent_at` lines). The clock starts when `SV_SpawnServer` initializes the game; a `map_restart` is not followed. |
| `-agentstep <ms>` (command-line option) | Every main-loop pass advances `Sys_Milliseconds` by exactly `<ms>` (a fake clock, no wall time), so frame times and the clock-taken random seed (`sv_game.c:SV_InitGameVM`'s `Com_Milliseconds()`) repeat. `com_maxfps` must allow `<ms>` frames (`1000 / com_maxfps <= ms`) or `Com_Frame` waits forever. Keep sound off (`s_initsound 0`). |
| `agent_quit` | Exit immediately: no `q3config.cfg` write. |
| `+set vid_hidden 1` | Create the window hidden; rendering and capture still work; hardware gamma is not applied. |

`agent_ents` JSON: `{"map", "skill" (g_spSkill), "gametype", "time" (seconds since the map started),
"level_time_ms" (the game's `level.time`), "filter", "entities": [{"num" (entity number), "classname",
"targetname", "target", "model", "model2", "netname" (strings, `""` when unset; netname for clients),
"origin" (`r.currentOrigin`), "angles" (a client's view angles, else `r.currentAngles`), "mins", "maxs",
"velocity" (a client's `ps.velocity`, else `s.pos.trDelta`), "health", "takedamage", "eType", "trType",
"contents", "flags", "onground" (bool), "groundentity" (entity number or -1; the world is 1022,
`ENTITYNUM_WORLD`), "waterlevel", "frame", "nextthink" (seconds since the map started, 0 when none),
"enemy" (entity number or -1), "spawnflags", "bot" (bool), "pm_type" (clients, else -1), "weapon",
"team" (clients, else -1), "score" (clients, else 0)}]}`. Floats are written with 9 significant digits
(round-trip exact), NaN/inf as `null`. Players and bots are entities 0-63 (classname `player`).
`"source"` is `"game"` when the qagame QVM wrote the entities (the QVMs built from this source:
`baseq3/vm-gpl.pk3`, `missionpack/vm-gpl.pk3`).

**Any mod (`"source": "engine"`).** A mod's own qagame has no `agent_game_ents`, so the engine
writes what it shares with every game module (`sharedEntity_t`: `entityState_t` + `entityShared_t`,
a client's `playerState_t`, the client slots), with the same keys: num,
model (a brush model's `*N`), netname, origin, angles, mins, maxs, velocity, eType, trType, contents,
onground, groundentity, frame, bot, pm_type, weapon, team, score, and health for clients. Fields
that only the mod holds are `null`: classname (except clients: `player`), other models and model2,
targetname, target,
health of other entities, takedamage, flags, waterlevel, nextthink, enemy, spawnflags; and
`level_time_ms` (`time` comes from the engine's clock, the same as `agent_at`). A prefix filter can
only match `player`. An entity counts as in use when its `s.number` is its own number (the game
clears a freed one). On Team Arena's mpteam1 (CTF, two bots) every non-null field matched the full
dump for all 308 entities.

Vanilla commands that are useful here: `god`, `notarget`, `noclip`, `give <item>|all|weapons|ammo|health|armor`,
`weapon <n>`, `devmap`/`map`, `addbot`, `kick`, `viewpos`, `cg_fov`, `cg_draw2D 0`, `cg_drawGun 0`,
`r_speeds 1`, `timescale`, `timedemo 1` + `demo four`, `screenshot` / `screenshotJPEG`
(write `baseq3/screenshots/`), `r_showtris`, `r_lockpvs`, `r_drawworld 0`, `vminfo`, `vmprofile`.

You can also drive the engine by hand:
`./quake3 +safe +set vid_hidden 1 +set s_initsound 0 +devmap q3dm17 +agent_when_ready exec agent/x.cfg`.
Write the cfg into `baseq3/agent/` and end it with `agent_quit`. Arguments that contain spaces are
quoted when the command line is merged. A single token is cut at `MAX_TOKEN_CHARS` (1024), but
chaining cfg files keeps scripts readable. Always make sure no `quake3` process is left running
(`pkill -x quake3`).

### The same in every reference (`../quake`, `../quake2`, `../quake3`, `../rtcw`)

The four reference repos keep one agent interface; this table is the same in each AGENTS.md, so keep
them in step when one changes. Where a game differs, the cell says how.

| Piece | Quake | Quake II | Quake III | RtCW |
|---|---|---|---|---|
| `agentshot.py` map run: `--map --pos --angles --weapon --skill --fov --nohud --settle --bench --pause --cmd --width --height --show --sound --timeout --out` | yes | yes | yes (`--skill` is the bots' skill) | yes |
| `--demo` (timedemo + a capture) | yes | yes | yes | yes |
| `--game` (a mission pack or mod beside the base folder) | `-game` | `game` | `fs_game` | `fs_game` |
| `--ents`, `--ents-filter`, `--shot-at` (game time, s) | `sv.time` (map loads at 1.2) | level time (first frame 0.2) | since map start | since map start |
| `--fixed` (runs repeat byte for byte) | `-agentstep` + 1/72 s | `fixedtime` MS | `-agentstep` MS | `-agentstep` MS |
| `agent_ents` under a mod's own game code (`"source"`: `"game"` = every field, `"engine"` = only what the engine shares with any game, the rest `null`) | every field in every mod (`entvars_t` is the same in every progs.dat) | mission packs: every field (their library has the agent code); other mods: `"engine"` | Team Arena: every field (its qagame is built from this source); other mods: `"engine"` | other mods: `"engine"` |
| `state` = the screenshot's frame, `bench_state` = end of the bench | yes | yes | yes | yes |
| Headless Linux with no display | software and GL run (SDL offscreen) | soft runs offscreen; GL starts `xvfb-run` itself | starts `xvfb-run` itself | starts `xvfb-run` itself |
| Commands `setpos getpos agent_when_ready agent_sleep agent_capture <png> [state.json] agent_bench agent_info agent_quit agent_ents agent_at agent_key agent_loadtimes` | yes | yes | yes | yes |
| Pausing the world | vanilla `pause` (`pausable 1`) | vanilla `pause` | `agent_pause` | `agent_pause` |
| Hiding the HUD | vanilla `viewsize 120` | `agent_hud 0` | vanilla `cg_draw2D 0` | vanilla `cg_draw2D 0` |
| Game-specific extras | `--renderer soft\|gl` | `--renderer soft\|gl` | `--bots`, `--gametype`, `--maxfps`, `--windowed` | `--mp --team --class`, `--save/--load`, `agent_pregame`, `agent_team`, `--maxfps`, `--windowed` |

## Deviations from upstream id source

To see the exact edits, diff against upstream id-Software/Quake-III-Arena commit dbe4ddb (`git log`
here starts with the pristine upstream import). Every edited line in id's files carries a
`SDL port` comment.

Platform layer (new files in `Quake-III-Arena/code/sdl/`, replacing the X11/OSS parts of
`code/unix/`; one code base for macOS and Linux, built by `Quake-III-Arena/Makefile.sdl`):
- `sys_sdl.c`: id's `unix/unix_main.c` (main, tty console, event queue, `Sys_*`) adapted: chdir to
  the executable's directory (`_NSGetExecutablePath` or `/proc/self/exe`), **`fs_homepath` defaults
  to the install directory** (configs, demos and screenshots go to `./baseq3`, not `~/.q3a`),
  arch strings, no native game modules, command line arguments with spaces are quoted.
- `sdl_glimp.c`: `GLimp_*` over SDL (OpenGL 2.1 compatibility context), the same extensions and
  cvars as `unix/linux_glimp.c` (`GL_ARB_multitexture`, `GL_EXT_texture_env_add`,
  `GL_EXT_compiled_vertex_array` and `GL_S3_s3tc` when present; macOS has no compiled vertex
  arrays or S3_s3tc), hardware gamma via `SDL_SetWindowGammaRamp`. A fullscreen request uses a real
  mode change; if the display has no exact match the renderer uses the size SDL gives.
  The 1999 chipset workarounds are dropped. `r_logFile` and `r_glDriver` do nothing.
- `sdl_qgl.c`: with `USE_SDL`, `renderer/qgl.h` maps `qgl*` to `gl*` (id's `qgl_linked.h`) and the
  binary links OpenGL.framework / libGL; only the extension pointers remain.
- `sdl_input.c`: keyboard/mouse (relative mouse mode; released while the console is down in a
  window, like Linux), the key left of "1" always toggles the console, Cmd/Alt+Enter, Cmd+Q.
  No joystick.
- `sdl_snd.c`: `SNDDMA_*` over SDL audio (cvars `sndbits`, `sndspeed`, `sndchannels`, `s_khz` as in Linux).
- `vm_none.c`: stubs for the QVM compiler.
- No x86 assembly (`ftol.nasm`, `snapvector.nasm`, `matha.s`, `snd_mixa.s`); id's C fallbacks are used.

Agent tooling (debug aids, not original; none of it changes game or renderer behavior):
- `agent.c` (commands above; wraps the renderer export table `re.BeginFrame/RenderScene/EndFrame`
  for timing), `agent_sv.c` (server side of `setpos`/`getpos`), `agent_ref.c` (captures and renderer
  counters, called from `GLimp_EndFrame`), `agent_ref.h`.
- `sys_sdl.c` calls `Agent_Init` in `Sys_Init` and `Agent_Frame` after every `Com_Frame`.
- `sdl_glimp.c`: `vid_hidden`; a hidden window with `r_fullscreen 1` keeps `glConfig.isFullscreen`
  set so it renders like the fullscreen game.
- `agent_game.c`: compiled into the qagame QVM (`Makefile.sdl` `GAME_SRC`) against the game's own
  `g_local.h`. A QVM exports no symbols and writes files only in the game folder, so `agent_ents`
  (`agent_sv.c`) runs the server console command `agent_game_ents` with the console redirected
  (`Com_BeginRedirect`) and writes the JSON itself; the QVM prints floats as their bits (its
  `sprintf` has no `%g`). `game/g_svcmds.c:ConsoleCommand` dispatches that command (marked
  `SDL port`). Read-only. The same file goes into Team Arena's qagame (`missionpack/vm-gpl.pk3`).
  When the game doesn't answer (a mod's own QVM), `agent_sv.c:Agent_SV_WriteSharedEnts` writes
  the engine-side fields instead.
- `-agentstep` (opt-in): `sys_sdl.c` advances a fake clock once per main-loop pass and takes the
  option out of the command line, and `unix/unix_shared.c:Sys_Milliseconds` returns the fake clock
  while the option is on (marked `SDL port`). Without the option the clock is unchanged.
- No other id file was changed for the tooling, except the GE timing addition below (whose
  `sv.game` stage also starts `agent_at`'s clock).
- GE timing addition (map-load stages, `agent_loadtimes`): `Agent_LoadStage` in `sdl/agent.c`, its prototype in `qcommon/qcommon.h`, and one-line calls marked `// GE timing addition` in `server/sv_init.c` (`SV_SpawnServer`), `client/cl_parse.c` (`CL_ParseGamestate`), `client/cl_main.c` (`CL_DownloadsComplete`, `CL_StartHunkUsers`) and `client/cl_cgame.c` (`CL_InitCGame` and the cgame's map syscalls). They read the clock only; game behaviour is unchanged.

Engine edits (64-bit and toolchain; each marked `SDL port`):
- `qcommon/vm.c:VM_Call` copies its varargs into an array for the interpreter (it passed `&callnum`
  and relied on the 32-bit cdecl stack layout); `VM_Create` uses the interpreter when there is no
  compiler for the CPU.
- `qcommon/md4.c`: `UINT4` is `unsigned int` (was `unsigned long`; wrong pak checksums and
  "aas file out of date" on 64-bit).
- `qcommon/files.c`: pak list `qsort` element size `sizeof(char *)` (was 4).
- `qcommon/common.c`: hunk alignment through `intptr_t`; zone blocks aligned to pointer size (was 4);
  `<netinet/in.h>` on macOS.
- `renderer/tr_main.c`: `SWAP_DRAW_SURF` swaps the whole `drawSurf_t` (16 bytes with a 64-bit pointer).
- `client/cl_cin.c`: RoQ motion offsets `mcomp[]` are signed `int` (were `unsigned int`), and the
  buffer delta `t[]` is computed without 32-bit pointer wrap-around.
- `botlib/be_ai_chat.c:BotNextConsoleMessage` copies only the data members into the QVM's
  `bot_consolemessage_t` (the 64-bit struct with its two pointers overran it).
- `game/q_math.c:Q_rsqrt`, `qcommon/cm_trace.c:SquareRootFloat`: the float bit hack uses `int` (was `long`).
- `renderer/tr_backend.c:RE_StretchRaw` flushes the surface batched in `tess` before drawing the
  cinematic. Vanilla bug that only shows on non-4:3 modes (which modern displays force): the black
  side clear from `cl_scrn.c:SCR_DrawScreenField` was flushed at the swap, over the cinematic, so
  the intro and the tier-win cinematics were black.
- `q3_ui/ui_main.c`: `ui_cdkeychecked` defaults to 1 (was 0): no CD key prompt on the main menu
  (`ui_menu.c:UI_MainMenu`).
- `renderer/tr_image.c:LoadBMP` reads 32-bit header fields as `int` (was `long`).
- Pointer-to-int casts made explicit (`(int)(size_t)` / `intptr_t`, same values): field offset macros
  (`qcommon/msg.c` NETF/PSF, `botlib/be_ai_goal.c`, `be_ai_weap.c`), `tr_bsp.c`, `tr_model.c`,
  `tr_animation.c`, `cm_polylib.c`, `tr_init.c`, `vm.c`, `vm_interpreted.c`, `sv_client.c`, and the
  `strncpy` syscall return values in `cl_cgame.c`, `cl_ui.c`, `sv_game.c`.
- `game/q_shared.h`: a macOS block (little endian, `CPUSTRING` `macos-arm64`/`macos-x86_64`), Linux
  `CPUSTRING`s for x86_64/aarch64 (the version string only), `<stdint.h>`.
- `renderer/qgl.h`: `USE_SDL` includes `<OpenGL/gl.h>` / `<GL/gl.h>` and uses `qgl_linked.h`.
- `unix/unix_shared.c`: the C `Sys_SnapVector`/`fastftol` are used on all non-x86 builds (the Linux
  ones were in nasm).
- `Makefile.sdl`: botlib is built with `-fno-tree-vectorize`: `l_memory.c:GetMemory` blocks are only
  8-byte aligned and GCC's vectorizer stores 16 bytes aligned into them (`movaps`), a SIGSEGV in
  `l_precomp.c:PC_Directive_define` when a map sets up the bots on x86_64 Linux (bots, and Team
  Arena's menus, which go through the same precompiler).
- Toolchain: lcc and q3asm are built with `-std=gnu89` and `_FORTIFY_SOURCE` off (for cpp's own
  `memmove`); `lcc/src/alloc.c` aligns its arenas for `long double` (16 bytes on x86_64; `q3rcc`
  crashed on x86_64 Linux). The QVMs are the same either way. The engine is built with
  `-fno-strict-aliasing -ffp-contract=off -fgnu89-inline -fno-common`.
- Linux-only vanilla defaults stay as id set them (`tr_init.c`: `r_stencilbits 0`,
  `r_ext_texture_env_add 0`; `cl_keys.c` handles Alt+Enter).

## Where things are

| Area | Files |
|---|---|
| Main loop, cvars, commands, filesystem (pk3, pure) | `qcommon/common.c`, `cvar.c`, `cmd.c`, `files.c` |
| QVM loader / interpreter / syscalls | `qcommon/vm.c`, `vm_interpreted.c`; `client/cl_cgame.c`, `cl_ui.c`, `server/sv_game.c` (syscall tables) |
| Network protocol / delta compression | `qcommon/msg.c` (field tables), `net_chan.c`, `huffman.c`, `client/cl_parse.c`, `server/sv_snapshot.c` |
| Collision / BSP / patches | `qcommon/cm_load.c`, `cm_trace.c`, `cm_patch.c`, `cm_test.c`, `qcommon/qfiles.h` (file formats) |
| Server | `server/sv_main.c`, `sv_init.c`, `sv_client.c`, `sv_game.c`, `sv_world.c`, `sv_bot.c` |
| Client | `client/cl_main.c`, `cl_input.c` (usercmds), `cl_cgame.c` (time, snapshots), `cl_scrn.c`, `cl_console.c`, `cl_keys.c`, `cl_cin.c` (RoQ) |
| Sound | `client/snd_dma.c`, `snd_mix.c`, `snd_mem.c`, `snd_adpcm.c`, `snd_wavelet.c` |
| Renderer | `renderer/tr_main.c` (views, sorting), `tr_world.c` (PVS, surfaces), `tr_shader.c` (shader scripts), `tr_shade.c` / `tr_shade_calc.c` (stages, deforms, tcMods), `tr_backend.c`, `tr_bsp.c`, `tr_image.c` (images, gamma, overbright), `tr_sky.c`, `tr_flares.c`, `tr_marks.c`, `tr_mesh.c` (md3), `tr_curve.c` (patches), `tr_light.c`, `tr_init.c` (cvars, screenshots) |
| Game logic (qagame QVM) | `game/g_*.c` (entities, items, combat, weapons `g_weapon.c`, movers, triggers, clients), `ai_*.c` (bot brains) |
| Shared player movement | `game/bg_pmove.c`, `bg_slidemove.c`, `bg_misc.c` (item list), `bg_public.h` |
| Bot library (engine side) | `botlib/be_aas_*.c` (navigation), `be_ai_*.c` (goals, moves, weapons, chat), `l_*.c` (script parser) |
| cgame QVM (HUD, effects, prediction) | `cgame/cg_draw.c`, `cg_view.c`, `cg_ents.c`, `cg_weapons.c`, `cg_effects.c`, `cg_predict.c`, `cg_players.c`, `cg_event.c` |
| Menus (ui QVM) | `q3_ui/ui_*.c` (Q3A menus; `code/ui/` is Team Arena's) |
| Shared types / API | `game/q_shared.h`, `game/g_public.h`, `cgame/cg_public.h`, `ui/ui_public.h`, `cgame/tr_types.h`, `renderer/tr_public.h` |
