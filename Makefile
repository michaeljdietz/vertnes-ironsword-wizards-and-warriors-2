CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra

# For the tests only: the core's source (github.com/michaeljdietz/vertnes-libretro) and your game.
CORE    ?= ../vertnes-libretro
ROM     ?=
FRAMES  ?= 300

SOURCES   = vertnes_ironsword.c kit/romtool.c kit/asm6502.c kit/sha1.c
HEADERS   = kit/romtool.h kit/asm6502.h kit/sha1.h
GAME_CODE = build/runtime_s.h build/spawns_s.h build/screens_s.h

TEST_FLAGS = -O2 -Wall -Wextra -Wno-unused-function -Ibuild -I$(CORE)/include -I$(CORE)/src
TEST_CORE  = $(addprefix $(CORE)/src/,axrom.c nes_ppu.c nes_cpu.c nes_apu.c nes_vert_ext.c sha1.c)

all: vertnes-ironsword

vertnes-ironsword: $(SOURCES) $(HEADERS) $(GAME_CODE)
	$(CC) $(CFLAGS) -Ibuild -o $@ $(SOURCES)

# The added game code as C strings
build/%_s.h: %.s kit/embed.sh
	@mkdir -p build
	sh kit/embed.sh $< > $@

build/vert.nes: vertnes-ironsword
	@test -n "$(ROM)" || { echo 'Set ROM="your Ironsword.nes"'; exit 1; }
	./vertnes-ironsword "$(ROM)" $@

build/rooms build/screens build/playthrough: build/%: tests/%.c tests/harness.h tests/tall_view.h kit/asm6502.c $(GAME_CODE)
	@test -d "$(CORE)/src" || { echo "Core not found. Set CORE=folder with its src and include"; exit 1; }
	$(CC) $(TEST_FLAGS) -o $@ $< kit/asm6502.c $(TEST_CORE)

test: build/rooms build/screens build/vert.nes
	./build/screens build/vert.nes "$(ROM)"
	./build/rooms build/vert.nes "$(ROM)" $(FRAMES)

playthrough: build/playthrough build/vert.nes
	./build/playthrough build/vert.nes

downloads: $(GAME_CODE)
	sh kit/release.sh vertnes-ironsword $(SOURCES)

clean:
	rm -rf vertnes-ironsword build

.PHONY: all test playthrough downloads clean
