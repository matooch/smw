TARGET_EXEC:=smw

SRCS:=$(wildcard smb1/*.c smbll/*.c src/*.c src/snes/*.c) third_party/gl_core/gl_core_3_1.c
OBJS:=$(SRCS:%.c=%.o)

PYTHON:=/usr/bin/env python3
# -Wno-tautological-constant-out-of-range-compare: apple clang 21 errors on smb1/smb1_00.c:963 (translated code, logic unchanged)
CFLAGS:=$(if $(CFLAGS),$(CFLAGS),-O2 -fno-strict-aliasing -Werror -Wno-tautological-constant-out-of-range-compare )
CFLAGS:=${CFLAGS} $(shell sdl2-config --cflags) -DSYSTEM_VOLUME_MIXER_AVAILABLE=0 -I.

# On Darwin the linker over-aligns large common symbols beyond the segment limit.
ifeq ($(shell uname -s),Darwin)
    CFLAGS += -fno-common
endif

ifeq (${OS},Windows_NT)
    WINDRES:=windres
#    RES:=sm.res
    SDLFLAGS:=-Wl,-Bstatic $(shell sdl2-config --static-libs)
    COOP_LIBS:=-lws2_32
else
    SDLFLAGS:=$(shell sdl2-config --libs) -lm
endif

.PHONY: all clean clean_obj test

# ROM-free unit tests: each tests/X_test.c becomes its own program, no SDL, no ROM.
# Exclude game integration modules that need SDL or game headers.
TESTS:=$(wildcard tests/*_test.c)
OW_SRCS:=$(filter-out src/ow_mode.c src/ow_spawn_game.c src/ow_fort_game.c src/ow_fort_draw.c src/ow_enemy.c src/ow_level.c src/ow_render.c src/ow_family_gfx.c src/ow_edit.c src/ow_hud.c src/ow_shift.c src/ow_saveio.c src/ow_cam.c src/ow_zones.c src/ow_folk_game.c src/ow_haunt_game.c src/ow_power.c src/ow_input.c src/ow_console.c src/ow_boss_game.c src/ow_side_game.c src/ow_arena.c src/ow_yoshi_game.c src/ow_yoshi_draw.c src/ow_yoshi_script.c src/ow_jobs_game.c src/ow_music.c src/ow_jobs_script.c src/ow_plan_game.c src/ow_pvp.c,$(wildcard src/ow_*.c))

all: $(TARGET_EXEC) smw_assets.dat
$(TARGET_EXEC): $(OBJS) $(RES)
	$(CC) $^ -o $@ $(LDFLAGS) $(SDLFLAGS) $(COOP_LIBS)

# Only the desktop entry point differs. Keep the campaign objects reusable.
BIOME_OBJS:=tools/biome.o tools/biome_main.o
biome: $(filter-out src/main.o,$(OBJS)) $(BIOME_OBJS) $(RES)
	$(CC) $^ -o $@ $(LDFLAGS) $(SDLFLAGS) $(COOP_LIBS)

tools/biome_main.o: src/main.c
	$(CC) -c $(CFLAGS) -DBIOME -MMD -MP $< -o $@

%.o : %.c
	$(CC) -c $(CFLAGS) -MMD -MP $< -o $@

#$(RES): src/platform/win32/smw.rc
#	@echo "Generating Windows resources"
#	@$(WINDRES) $< -O coff -o $@

smw_assets.dat:
	@echo "Extracting game resources"
	$(PYTHON) assets/restool.py

# Rebuild objects whose headers changed; stale struct layouts corrupt memory silently.
-include $(OBJS:.o=.d) $(BIOME_OBJS:.o=.d)

test:
	@mkdir -p tests/bin
	@for t in $(TESTS); do \
		bin=tests/bin/$$(basename $$t .c); \
		echo "== $$t"; \
		$(CC) -O1 -Wall -Werror -I. -Isrc $$t $(OW_SRCS) -o $$bin || exit 1; \
		./$$bin || exit 1; \
	done
	@if command -v python3 >/dev/null; then echo "== tests/gfx_encode_test.py"; python3 tests/gfx_encode_test.py || exit 1; echo "== tests/ow_terrain_pack_test.py"; python3 tests/ow_terrain_pack_test.py || exit 1; echo "== tests/ow_fort_build_test.py"; python3 tests/ow_fort_build_test.py || exit 1; echo "== tests/launcher_test.py"; python3 tests/launcher_test.py || exit 1; echo "== tests/package_test.py"; python3 tests/package_test.py || exit 1; fi

# World preview tool (tickets 035, 056): standalone, ROM-free; not part of `all`.
ow_preview: tools/ow_preview.c src/ow_gen2.c src/ow_biome.c src/ow_pocket.c src/ow_fort.c src/ow_noise.c src/ow_rng.c src/ow_decor.c
	$(CC) -O2 -Wall -Wextra -Werror -Isrc -o tools/ow_preview tools/ow_preview.c src/ow_gen2.c src/ow_biome.c src/ow_pocket.c src/ow_fort.c src/ow_noise.c src/ow_rng.c src/ow_decor.c

clean: clean_obj clean_gen
clean_obj:
	@$(RM) biome $(BIOME_OBJS) $(BIOME_OBJS:.o=.d) $(OBJS) $(OBJS:.o=.d) $(TARGET_EXEC)
	@$(RM) tests/*.o tests/*.d
	@rm -rf tests/bin
clean_gen:
	@$(RM) $(RES) smw_assets.dat
	@rm -rf assets/__pycache__
