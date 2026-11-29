#!/bin/sh
# Launch Quake III Arena (id Software GPL source, SDL2 port for macOS and Linux). Extra args go to the
# engine, e.g.  ./run.sh +set r_fullscreen 0   or   ./run.sh +map q3dm17
cd "$(dirname "$0")" || exit 1
[ -x ./quake3 ] || make || exit 1
exec ./quake3 "$@"
