# 055 — Biome map: surface regions and underground pockets

Phase: 9 (3b groundwork) · Depends on: 054 · Branch: ow/055-biome-map · Status: todo

## Goal
A pure biome map (BIOMES.md, "Biome map"):
- surface regions of 300-900 columns along X, with blended edges;
- underground layers by depth;
- pocket biomes in Worley cells in the cavern layers.

Integer only, deterministic, and unbounded in X like 054.

## Files
- **new:** `src/ow_biome.c`, `src/ow_biome.h`, `tests/ow_biome_test.c`
- **edit:** `src/ow_gen2.c` (use `OwBiomeAt` instead of its own biome noise; keep the 048 proportion asserts
  passing), `tools/ow_preview.c` (a biome view: colour per biome)
- **do not touch:** game code

## Spec
- **Surface families:** plains, forest, sky heights, night garden (4; desert and snow stay as material variants of
  plains).
- **Layers:** surface band (to 30 rows below the surface), upper caverns, deep caverns, lava layer (the last 60 rows
  above the floor).
- **Pocket biomes:** flooded maze, lava cave, ghost cellar, castle ruins, mushroom grotto, root hollow.
- **API:**
  - `int OwSurfaceBiome(uint64_t seed, int x)`: regions of 300-900 columns.
  - `int OwSurfaceBlend(uint64_t seed, int x, int *other)`: 0..256 weight toward the neighbouring region inside a
    16-32 column transition, so 054's generator can lerp surface height and materials.
  - `int OwBiomeAt(uint64_t seed, int x, int y)`: the biome at any tile. It returns a pocket biome inside a pocket
    cell, else the layer biome under the surface biome.
- **Pocket cells:** Worley cells of about 80×60 tiles in the cavern layers. A cell becomes a pocket with probability
  1/6 (from `OwHash3(seed, cell)`), and its kind is picked from the hash with depth weights: castle ruins and lava
  deep only, root hollow shallow only.

## Acceptance
- [ ] No warnings, and `make test` passes. Tests, for seeds 1-3:
  - surface region widths are 300-900 (measure over 200,000 columns), and every family appears;
  - blends are 16-32 columns wide and monotonic;
  - pockets cover 10-25% of the cavern layers, and every pocket kind appears;
  - castle ruins never appear above the deep layer;
  - determinism, and no seam at negative x.
- [ ] `ow_preview` biome view writes an image (viewed by the reviewer, not committed).
- [ ] The 048/052 asserts still pass.

## Review (Claude, 2026-12-21)
Qwen (9d68fc4). Verdict: **accept.**
- **API matches the spec:** `OwSurfaceBiome`, `OwSurfaceBlend` (0..256), `OwLayerAt`, `OwBiomeAt`, `OwPocketCell` and `OwPocketKind`. Cell lookups round down, so negative x has no seam; integers only. `OwBiomeAt` takes the surface row as an extra argument, which is sensible since the surface lives in gen2.
- **Viewed:** the biome map, seed 1234, 4,096 columns from x = -2,000.
  - surface regions of plains, forest, sky and night, roughly 300-900 columns wide;
  - upper and deep cavern bands, with about 1 in 6 cells as coloured pockets;
  - a lava layer at the bottom.
- **Tests:** `make test` ×11, including the new `ow_biome_test`.
- **Not checked:** the gen2 blend change (it lerps surface height across a transition) was seen only in the test results, not on a surface frame.
