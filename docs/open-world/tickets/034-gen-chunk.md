# 034 — Chunk generator v2 (pure)

Phase: 3b · Depends on: 032 · Branch: ow/034-gen-chunk · Status: todo

## Goal
A pure generator that fills any 32 x 32 tile chunk of a deep world (4096 x 512 tiles) with surface hills, biomes, mixed
materials, caves and ore veins, using the 032 noise library. Not connected to the game yet.

## Context
- `src/ow_noise.h` (032), `src/ow_rng.h`. Rules: integers only, pure, no game headers.
- Today's generator is `src/ow_gen.c` (do not change it): one surface line and grass/dirt/stone bands, 27 rows.
- Design: `docs/open-world/PLAN.md` section 2.2b (read it in the planning checkout:
  `/Users/bigman/Github/smw/.claude/worktrees/open-world-plan-e32985/docs/open-world/PLAN.md`).

## Files
- create: `src/ow_gen2.c`, `src/ow_gen2.h`, `tests/ow_gen2_test.c`
- do not touch: everything else

## Spec
```c
enum { kOwChunk = 32, kOwWorld2W = 4096, kOwWorld2H = 512 };
typedef enum OwMat { kMatAir, kMatGrass, kMatDirt, kMatStone, kMatSand, kMatGravel, kMatClay, kMatMud, kMatSnow,
                     kMatIce, kMatCopper, kMatIron, kMatSilver, kMatGold, kMatGem, kMatBedrock, kMatCount } OwMat;
typedef enum OwBiome { kBiomePlains, kBiomeForest, kBiomeDesert, kBiomeSnow, kBiomeCount } OwBiome;
OwBiome OwBiomeAt(uint64_t seed, int x);          // surface biome of column x
int     OwSurface2(uint64_t seed, int x);          // surface row (0 = top of world)
void    OwGenChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);  // out[row][col]
```
Layers, in order (tune the numbers; write them as named constants):
1. **Biome:** `OwFractal1` at a large scale (~600 columns) split into 4 bands; biomes are at least ~150 columns wide.
2. **Surface:** around row 120; `OwFractal1` hills, amplitude by biome (plains 6, forest 12, desert 8, snow 16 rows).
   The world's first and last 4 columns are bedrock walls; the last 4 rows are bedrock.
3. **Materials:** top tile grass (desert: sand, snow: snow), then 3-6 rows of dirt (desert: sand), then stone. In stone,
   `OwFractal2` patches of gravel, clay and (snow) ice; mud patches below row 300.
4. **Caves:** below the surface + 8 rows: (a) noodle tunnels where |OwFractal2| < a small threshold, (b) caverns where a
   second, larger-scale OwFractal2 is above a threshold that lowers with depth (more caves deeper). Plus 1-2 surface
   entrances per biome (pick columns from the hash; carve a winding shaft down ~60 rows).
5. **Ores** (only replacing stone): copper rows 130-250, iron 180-350, silver 250-450, gold 330-500, gems 420-500; each
   from its own seeded OwWorley2 or OwFractal2 threshold so veins are small clusters; deeper ores rarer.
- Chunks must join seamlessly: every tile depends only on (seed, world x, world y), never on the chunk.

## Acceptance
- [ ] No warnings, `make test` passes. `ow_gen2_test` checks:
  - determinism: FNV-1a over 200 chunks for seed 1 is fixed (assert the printed value);
  - seams: a tile read via two different chunk calls is identical (compute 2 overlapping regions);
  - bedrock walls and floor present; air above the surface;
  - for seeds 1, 2, 3: every ore appears at least once within its depth range and never outside it; caves (air below
    the surface) exist; all 4 biomes appear across the world;
  - material counts per seed printed (stone, dirt, air-underground, each ore) — paste them in the report.
- [ ] Speed: generating all 128 x 16 chunks of one world takes < 2 s at -O2 (print the time from the test via
      clock() — allowed in the test only).

## Out of scope
Game hookup, the block registry, art, structures, liquids, trees.

## Review (Claude, 2026-12-20)
Qwen (0b54f6b). Verdict: **accept, tuning follows in 048.** Pure, integer-only and seamless, with every value a named constant; tests check determinism, seams, bedrock and ore depth ranges. I merged the 032 noise fix into the chain (1b22a9d on ow/035-gen-preview); the tests still pass and the hash changed as expected. The proportions are wrong, though:
- caves are about half the underground;
- gravel and clay are speckle and outnumber stone;
- silver is more common than copper, and gems are common;
- hills are low.

Seen in the preview images (viewed locally; not committed). Ticket 048 tunes it against numeric targets.
