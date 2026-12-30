CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra

# For the tests only. The core has its own repo: CORE=folder that holds its src and include. ROMs are your own.
CORE    ?= ../nes_vert_v3
ROM     ?=
FRAMES  ?= 300
CORESRC  = $(addprefix $(CORE)/src/,axrom.c nes_ppu.c nes_cpu.c nes_apu.c nes_vert_ext.c sha1.c)
TESTCC   = $(CC) -O2 -w -I$(CORE)/include -I$(CORE)/src -Itests
PROBES   = $(basename $(notdir $(wildcard research/*.c)))

all: vertnes-ironsword

vertnes-ironsword: ironsword_transform.c sha1.c sha1.h spawn_patches.h
	$(CC) $(CFLAGS) -o $@ ironsword_transform.c sha1.c

build out gfx:
	mkdir -p $@

build/vert.nes: vertnes-ironsword | build
	@test -n "$(ROM)" || { echo 'set ROM="Ironsword (U).nes"'; exit 1; }
	./vertnes-ironsword "$(ROM)" $@

build/map_exact_suite: tests/map_exact_suite.c spawn_patches.h | build
	$(TESTCC) -o $@ $< $(CORESRC)

build/playthrough: tests/playthrough.c tests/playthrough_driver.h tests/map_exact_suite.c spawn_patches.h | build
	$(TESTCC) -o $@ $< $(CORESRC)

# every room against the maps in the ROM, and the game's memory against the original
test: build/map_exact_suite build/vert.nes
	./build/map_exact_suite build/vert.nes "$(ROM)" $(FRAMES)

# guided run from the title screen to the credits
playthrough: build/playthrough build/vert.nes | out
	./build/playthrough build/vert.nes

probes: $(addprefix build/,$(PROBES)) | out gfx
$(addprefix build/,$(PROBES)): build/%: research/%.c research/h.h tests/playthrough_driver.h tests/map_exact_suite.c | build
	$(TESTCC) -Iresearch -o $@ $< $(CORESRC)

clean:
	rm -rf vertnes-ironsword build

.PHONY: all test playthrough probes clean
