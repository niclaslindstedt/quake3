# Quake III Arena (id Software GPL release) -- SDL2 build for macOS and Linux, kept as a vanilla reference.
#   make              build ./quake3, baseq3/vm-gpl.pk3 (the game QVMs compiled from the GPL source)
#                     and missionpack/vm-gpl.pk3 (Team Arena's qagame from the same source)
#   make data         copy game data from your own Quake III Arena install (GAMEDIR) into baseq3/ (and missionpack/)
#   make run          build (if needed) and start the game
#   make clean        remove build output
# Pass engine arguments with ARGS, e.g.  make run ARGS="+set r_fullscreen 0 +map q3dm17"
# Game data is copyrighted and is never part of this repository.

SRC      := Quake-III-Arena
MAKE_Q3   = $(MAKE) -s -C $(SRC) -f Makefile.sdl INSTALLDIR=$(CURDIR)
GAMEDIR  ?= $(HOME)/Games/Quake 3
ARGS     ?=

all:
	$(MAKE_Q3) install

data:
	@mkdir -p baseq3
	@set -e; found=0; for p in "$(GAMEDIR)"/baseq3/*.[pP][kK]3; do \
		[ -f "$$p" ] || continue; found=1; \
		n=$$(basename "$$p" | tr 'A-Z' 'a-z'); echo "copy $$p -> baseq3/$$n"; cp -p "$$p" "baseq3/$$n"; done; \
	[ $$found = 1 ] || { echo "no paks in $(GAMEDIR)/baseq3 (set GAMEDIR=...)"; exit 1; }
	@for p in "$(GAMEDIR)"/missionpack/*.[pP][kK]3; do [ -f "$$p" ] || continue; mkdir -p missionpack; \
		n=$$(basename "$$p" | tr 'A-Z' 'a-z'); echo "copy $$p -> missionpack/$$n"; cp -p "$$p" "missionpack/$$n"; done
	@for k in "$(GAMEDIR)/q3key" "$(GAMEDIR)/baseq3/q3key"; do \
		if [ -f "$$k" ]; then cp -p "$$k" baseq3/q3key; echo "copy $$k -> baseq3/q3key"; break; fi; done

run: all
	@[ -f baseq3/pak0.pk3 ] || { echo "baseq3/pak0.pk3 missing: run 'make data' (GAMEDIR=/path/to/Quake 3)"; exit 1; }
	./quake3 $(ARGS)

clean:
	$(MAKE_Q3) clean
	rm -f quake3 baseq3/vm-gpl.pk3

.PHONY: all data run clean
