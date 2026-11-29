#!/usr/bin/env python3.12
"""agentshot.py -- drive vanilla Quake III Arena from scripts: load a map, place the player,
pick a weapon, take a screenshot and collect fps / renderer statistics.
Same interface as the Quake 1 and Quake 2 tools (quake/tools/agentshot.py, quake2/tools/agentshot.py).

Examples
  tools/agentshot.py --map q3dm17 --out /tmp/q3dm17
  tools/agentshot.py --map q3dm17 --pos 488 -968 352 --angles 0 90 0 --weapon railgun \\
      --pause --bench 120 --out /tmp/shot
  tools/agentshot.py --map q3dm1 --width 1280 --height 720 --nohud --cmd "cg_drawGun 0" --out /tmp/x
  tools/agentshot.py --map q3dm6 --bots 3 --settle 600 --out /tmp/fight   # bots need time to show up
  tools/agentshot.py --demo four --out /tmp/four       # timedemo benchmark (four.dm_66 is in pak6)

Headless Linux: run under a virtual X server, e.g. xvfb-run -a tools/agentshot.py ... (Mesa llvmpipe).

Outputs <out>.png (native engine resolution), <out>.json (bench + state), <out>.log
(engine output). Prints the JSON to stdout. Exit status 0 on success.
Positions are the player origin (the eye is origin + 26 z when standing: DEFAULT_VIEWHEIGHT).
Angles are pitch yaw roll in degrees (pitch > 0 looks down, yaw 0 = +x, 90 = +y).
"""

import argparse
import json
import os
import re
import subprocess
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE = os.path.join(ROOT, "quake3")
AGENT_DIR = os.path.join(ROOT, "baseq3", "agent")   # cfg scratch files (exec'd as agent/*.cfg)

# name -> (item pickup name for "give", weapon number for the cgame "weapon" command)
# (game/bg_misc.c:bg_itemlist, game/bg_public.h:weapon_t)
WEAPONS = {
    "gauntlet": ("Gauntlet", 1),
    "machinegun": ("Machinegun", 2),
    "shotgun": ("Shotgun", 3),
    "grenadelauncher": ("Grenade Launcher", 4),
    "rocketlauncher": ("Rocket Launcher", 5),
    "lightning": ("Lightning Gun", 6),
    "railgun": ("Railgun", 7),
    "plasmagun": ("Plasma Gun", 8),
    "bfg": ("BFG10K", 9),
}
WEAPON_ALIASES = {"g": "gauntlet", "mg": "machinegun", "sg": "shotgun", "gl": "grenadelauncher",
                  "rl": "rocketlauncher", "lg": "lightning", "lightninggun": "lightning",
                  "rg": "railgun", "rail": "railgun", "pg": "plasmagun", "plasma": "plasmagun",
                  "bfg10k": "bfg"}
BOTS = ["sarge", "anarki", "doom", "major", "visor", "xaero", "klesk", "orbb", "hunter",
        "slash", "grunt", "bitterman", "keel", "lucy", "ranger", "razor", "uriel", "mynx"]


def parse_args():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--map", help="map to load, e.g. q3dm17, q3dm1, q3tourney2, q3ctf1")
    p.add_argument("--demo", help="run a timedemo instead (e.g. four) and report fps")
    p.add_argument("--pos", nargs=3, type=float, metavar=("X", "Y", "Z"), help="player origin")
    p.add_argument("--angles", nargs=3, type=float, metavar=("PITCH", "YAW", "ROLL"), help="view angles")
    p.add_argument("--weapon", help="gauntlet machinegun shotgun grenadelauncher rocketlauncher lightning "
                                    "railgun plasmagun bfg (or 1-9, mg/sg/gl/rl/lg/rg/pg, or the item name)")
    p.add_argument("--gametype", type=int, default=0, help="g_gametype: 0 FFA (default), 1 tourney, 3 team, 4 CTF")
    p.add_argument("--bots", type=int, default=0, help="add this many bots (addbot, skill --skill)")
    p.add_argument("--skill", type=int, default=3, help="bot skill 1-5 (default 3)")
    p.add_argument("--no-god", action="store_true", help="don't enable god mode")
    p.add_argument("--no-notarget", action="store_true", help="don't enable notarget")
    p.add_argument("--pause", action="store_true", help="freeze the world before measuring/capturing (cl_paused)")
    p.add_argument("--nohud", action="store_true", help="hide the 2D HUD (cg_draw2D 0)")
    p.add_argument("--fov", type=float, help="cg_fov (default 90)")
    p.add_argument("--maxfps", type=int, help="com_maxfps (vanilla default 85 caps the frame rate)")
    p.add_argument("--settle", type=int, default=150,
                   help="frames to wait after setup (default 150: the weapon switch and its name overlay)")
    p.add_argument("--bench", type=int, default=60, help="frames to measure (default 60)")
    p.add_argument("--width", type=int, default=640)
    p.add_argument("--height", type=int, help="default: width * 3/4")
    p.add_argument("--cmd", action="append", default=[], help="extra console command (repeatable), run after setup")
    p.add_argument("--show", action="store_true", help="show the window (default: hidden); implies --windowed")
    p.add_argument("--windowed", action="store_true",
                   help="render like a window: no overbright lighting (default: like the fullscreen game)")
    p.add_argument("--sound", action="store_true", help="enable sound/music (default: off)")
    p.add_argument("--timeout", type=float, default=90)
    p.add_argument("--out", required=True, help="output path without extension")
    a = p.parse_args()
    if not a.map and not a.demo:
        p.error("--map or --demo is required")
    if a.angles and not a.pos:
        p.error("--angles requires --pos")
    return a


def weapon_cmds(name):
    if name is None:
        return []
    key = name.lower().replace(" ", "").replace("-", "")
    if key.isdigit():
        n = int(key)
        key = next((k for k, v in WEAPONS.items() if v[1] == n), key)
    key = WEAPON_ALIASES.get(key, key)
    if key not in WEAPONS:
        sys.exit(f"unknown weapon {name!r}; choose from {', '.join(WEAPONS)}")
    item, num = WEAPONS[key]
    cmds = [] if key == "gauntlet" else [f"give {item}"]
    return cmds + ["give ammo", f"weapon {num}"]


def write_cfg(name, lines):
    with open(os.path.join(AGENT_DIR, name), "w") as f:
        f.write("\n".join(lines) + "\n")


def run(args):
    if not os.path.exists(ENGINE) or not os.path.exists(os.path.join(ROOT, "baseq3", "vm-gpl.pk3")):
        subprocess.run(["make", "-s", "-C", ROOT], check=True)
    if not os.path.exists(os.path.join(ROOT, "baseq3", "pak0.pk3")):
        sys.exit("baseq3/pak0.pk3 missing: run 'make data'")
    os.makedirs(AGENT_DIR, exist_ok=True)
    out = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    png, js, log = out + ".png", out + ".json", out + ".log"
    for f in (png, js):
        if os.path.exists(f):
            os.remove(f)
    tag = f"{os.getpid()}"
    height = args.height or args.width * 3 // 4

    # +safe: don't exec your q3config.cfg (vanilla defaults); fs_homepath: the engine saves
    # archived cvars every frame, so point it at a scratch dir instead of baseq3/q3config.cfg
    home = os.path.join(AGENT_DIR, "home")
    os.makedirs(home, exist_ok=True)
    cmdline = [ENGINE, "+safe", "+set", "fs_homepath", home, "+set", "ttycon", "0",
               "+set", "r_fullscreen", "0" if (args.windowed or args.show) else "1",
               "+set", "r_mode", "-1", "+set", "r_customwidth", str(args.width),
               "+set", "r_customheight", str(height), "+set", "r_swapInterval", "0",
               "+set", "con_notifytime", "0"]
    if args.maxfps:
        cmdline += ["+set", "com_maxfps", str(args.maxfps)]
    if not args.show:
        cmdline += ["+set", "vid_hidden", "1"]
    if not args.sound:
        cmdline += ["+set", "s_initsound", "0"]

    if args.demo:
        # timedemo: the engine prints "N frames, S seconds: F fps"; capture a frame on the way
        write_cfg(f"d{tag}.cfg", [f"agent_capture {png}"])
        cmdline += ["+set", "timedemo", "1", "+demo", args.demo,
                    "+agent_sleep", "200", "exec", f"agent/d{tag}.cfg"]
    else:
        setup = []
        if not args.no_god:
            setup.append("god")
        if not args.no_notarget:
            setup.append("notarget")
        setup += weapon_cmds(args.weapon)
        if args.fov:
            setup.append(f"cg_fov {args.fov}")
        if args.nohud:
            setup.append("cg_draw2D 0")
        for i in range(args.bots):
            setup.append(f"addbot {BOTS[i % len(BOTS)]} {args.skill}")
        setpos = ""
        if args.pos:
            ang = " ".join(str(v) for v in args.angles) if args.angles else ""
            setpos = f"setpos {' '.join(str(v) for v in args.pos)} {ang}".strip()
        if setpos:
            setup.append(setpos)
        setup += args.cmd
        setup.append(f"agent_sleep {args.settle} exec agent/b{tag}.cfg")
        write_cfg(f"a{tag}.cfg", setup)

        # re-apply the position right before freezing, so falling/sliding doesn't move it;
        # let the new position reach the client (a few frames) before pausing
        p2 = []
        if setpos:
            p2.append(setpos)
        if args.pause:
            p2.append(f"agent_sleep 3 exec agent/p{tag}.cfg")
            write_cfg(f"p{tag}.cfg", ["agent_pause 1", f"agent_sleep 5 exec agent/c{tag}.cfg"])
        else:
            p2.append(f"agent_sleep 5 exec agent/c{tag}.cfg")
        write_cfg(f"b{tag}.cfg", p2)

        write_cfg(f"c{tag}.cfg", [
            f"agent_bench {args.bench} {js}",
            f"agent_sleep {args.bench + 2} exec agent/e{tag}.cfg",
        ])
        write_cfg(f"e{tag}.cfg", [f"agent_capture {png}", "agent_sleep 3 agent_quit"])

        # devmap: cheats (god, give, noclip) are allowed
        cmdline += ["+set", "g_gametype", str(args.gametype), "+devmap", args.map,
                    "+agent_when_ready", "exec", f"agent/a{tag}.cfg"]

    start = time.time()
    demo_re = re.compile(r"(\d+) frames, ([\d.]+) seconds: ([\d.]+) fps")
    demo_result = None
    lines = []

    def reader(stream):
        for line in stream:
            lines.append(line)

    env = os.environ.copy()
    if sys.platform.startswith("linux") and not (env.get("DISPLAY") or env.get("WAYLAND_DISPLAY")):
        sys.exit("no display for OpenGL: run under xvfb-run -a")
    if sys.platform.startswith("linux") and not args.sound:
        env.setdefault("SDL_AUDIODRIVER", "dummy")       # no ALSA errors on machines without sound

    with open(log, "w") as logf:
        proc = subprocess.Popen(cmdline, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL, text=True, errors="replace")
        t = threading.Thread(target=reader, args=(proc.stdout,), daemon=True)
        t.start()
        try:
            while proc.poll() is None:
                if args.demo:
                    m = demo_re.search("".join(lines[-5:]))
                    if m:
                        demo_result = {"frames": int(m.group(1)), "seconds": float(m.group(2)),
                                       "fps": float(m.group(3))}
                        time.sleep(0.5)     # let a pending capture finish
                        break
                # the engine drops to the console/menu on these and would just sit there
                fatal = next((l.strip() for l in lines[-30:]
                              if l.startswith(("Can't find map", "ERROR:", "Sys_Error:", "********************")) or
                              "couldn't open" in l or "Protocol" in l and "not supported" in l), None)
                if fatal:
                    print(f"engine error: {fatal}; see {log}", file=sys.stderr)
                    break
                if time.time() - start > args.timeout:
                    print(f"timeout after {args.timeout}s; see {log}", file=sys.stderr)
                    break
                time.sleep(0.05)
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()
            t.join(timeout=2)
            logf.write("".join(lines))

    for f in os.listdir(AGENT_DIR):
        if tag in f:
            os.remove(os.path.join(AGENT_DIR, f))

    if args.demo:
        if demo_result is None:
            return 1
        result = {"timedemo": dict(demo=args.demo, **demo_result),
                  "screenshot": png if os.path.exists(png) else None, "log": log}
        with open(js, "w") as f:
            json.dump(result, f, indent=2)
        print(json.dumps(result, indent=2))
        return 0

    if not os.path.exists(js):
        print(f"no stats written; see {log}", file=sys.stderr)
        return 1
    with open(js) as f:
        result = json.load(f)
    result["screenshot"] = png if os.path.exists(png) else None
    result["log"] = log
    with open(js, "w") as f:
        json.dump(result, f, indent=2)
    print(json.dumps(result, indent=2))
    return 0 if result["screenshot"] else 1


if __name__ == "__main__":
    sys.exit(run(parse_args()))
