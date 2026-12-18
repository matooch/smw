# 003 — Seeded terrain generator for one window

Phase: 1 · Depends on: 002 · Branch: ow/003-ow-gen · Status: todo

## Goal
A pure function fills a window of world tiles (surface, dirt, stone, air) from a seed, identical on every machine.

## Context
- PLAN §2.1–2.2. Phase 1 has one window only: 512 columns × 27 rows (= 32 screens × 16 columns, the size of a
  horizontal level's tile table, `blocks_map16_table_lo` at `g_ram+0xC800`).
- World tiles are our own ids, not Map16 numbers; ticket 005 maps them to Map16.

## Files
- create: `src/ow_world.h`, `src/ow_gen.c`, `tests/ow_gen_test.c`

## Steps
1. `ow_world.h`:
   ```c
   enum { kOwWindowW = 512, kOwWindowH = 27 };
   typedef enum OwTile { kOwAir = 0, kOwGrass, kOwDirt, kOwStone, kOwTileCount } OwTile;
   void OwGenWindow(uint64_t seed, uint8_t out[kOwWindowH][kOwWindowW]);
   int OwSurfaceRow(uint64_t seed, int x);   // row of the grass tile in column x
   ```
2. Surface: a height between rows 12 and 20 that changes by at most 1 per column, from `OwHash3` (e.g. smoothed
   random walk with value noise at 16-column knots, linear interpolation in integers).
3. Grass at the surface row, 3 dirt below, stone to the bottom; air above. Rows 25–26 always stone (floor).
4. Columns 0–1 and 510–511 are stone walls full height (window edges for Phase 1).

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes.
- [ ] Test: seed 1234 output FNV-1a checksum equals a golden value; same seed twice → same bytes.
- [ ] Test: seeds 1 and 2 differ.
- [ ] Test: for 50 seeds, every column has exactly one grass tile, surface rows 12–20, neighbours differ by ≤ 1.
- [ ] No floats/`rand`/`time` (grep as in 002).

## Out of scope
Caves, ores, biomes, chunks larger than one window.
