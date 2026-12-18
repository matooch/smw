# 003 — Seeded terrain generator for one window

Phase: 1 · Depends on: 002 · Branch: ow/003-ow-gen · Status: accepted (round 2)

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

## Review (Claude, 2026-12-18)
Verdict: **changes** (branch `ow/003-ow-gen`, commit 51eed35).
- Independent check over seeds 0–9,999 at `-O0` and `-O2`: one grass per interior column, rows 12–20, steps ≤ 1,
  walls and floor stone, `OwSurfaceRow` matches the window, identical output at both levels. All pass.
- **1 (blocking).** Only **2** dirt rows under the grass; the ticket asks for 3. `src/ow_gen.c`:
  `y < surface + kOwDirtDepth` must be `y <= surface + kOwDirtDepth` (seed 1234, column 100: rows 17 grass,
  18–19 dirt, 20 stone).
- **2.** The 50-seed test must check the dirt rows: rows surface+1 … surface+3 are dirt (unless ≥ row 25), and
  the row after is stone.
- **3.** The golden checksum changes with fix 1. Recompute it once after the fix and say so in the commit message.

## Re-review (Claude, 2026-12-18)
Verdict: **accept** (commit 796341e). One-character fix in `src/ow_gen.c`; the test now checks dirt depth. The
independent check (seeds 0–9,999, `-O0` and `-O2`, now requiring 3 dirt rows) finds 0 violations and identical
output at both levels. `make test` ok for all three tests; `make -j8` has no compiler warnings.
