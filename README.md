# Quake III Arena for macOS and Linux (id Software GPL source) — vanilla reference

Native macOS (Apple Silicon / x86_64) and Linux (x86_64 / aarch64) build of the original Quake III
Arena source released by id Software under the GPL
(https://github.com/id-Software/Quake-III-Arena, commit `dbe4ddb`, version 1.32b).
It is meant as a **vanilla reference**: you can check how the original game works, looks and
performs. The engine in `Quake-III-Arena/code/` is unchanged except for 64-bit and compiler fixes.
The SDL2 platform layer (video, input, audio) and the automation tooling live in
`Quake-III-Arena/code/sdl/` and `tools/`. The game modules (qagame, cgame, ui) are compiled from
the GPL source with id's own lcc and q3asm and run as QVMs in id's bytecode interpreter.

The first commit is the pristine upstream import, so `git diff <first commit>` shows every change.

## Requirements

macOS (Homebrew):

    brew install sdl2 pkg-config

Debian / Ubuntu:

    sudo apt install build-essential libsdl2-dev zlib1g-dev libgl-dev zip

## Game data (not included)

This repository contains source code only. Quake III Arena's game data is copyrighted: copy it
from your own copy of the game:

    make data                            # from ~/Games/Quake 3
    make data GAMEDIR="/path/to/Quake 3" # baseq3/pak0.pk3 ... pak8.pk3 (+ q3key)

If your install has no CD key, the main menu starts with the CD key prompt: press Accept with the
field empty (local games and bots need no key).

## Build and run

    make             # build ./quake3, baseq3/vm-gpl.pk3 (the game QVMs built from source)
                     # and missionpack/vm-gpl.pk3 (Team Arena's qagame from the same source)
    make run         # build if needed, then play (ARGS="+set r_fullscreen 0 +map q3dm17")
    ./run.sh         # same as make run

Vanilla defaults: 640x480 fullscreen (`r_mode 3`; on displays without that mode, the closest one).
For a native resolution use `+set r_mode -1 +set r_customwidth 1920 +set r_customheight 1080`.
Cmd/Alt+Enter toggles fullscreen, Cmd+Q quits on macOS, the key left of "1" opens the console.

## Automation

    tools/agentshot.py --map q3dm17 --pos 488 -968 352 --angles 10 45 0 --weapon railgun --out /tmp/shot

This loads the map, places the player, writes `/tmp/shot.png` and `/tmp/shot.json` (fps, render
timings, the renderer's `r_speeds` counters, player state). `--ents`/`--shot-at` dump the game's
entities and take the picture at set game times, `--fixed` makes a run repeat exactly, and on a
headless Linux machine the tool runs the engine under `xvfb-run` (Mesa llvmpipe) by itself.
See `AGENTS.md`.

## License

GPL v2: see `LICENSE` (and `Quake-III-Arena/README.txt` for the parts under other licenses).
