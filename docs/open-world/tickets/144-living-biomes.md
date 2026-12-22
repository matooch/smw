# 144 — Underground biomes and liquids in the real world

Phase: 9 · Depends on: 055, 056, 102 · Branch: ow/144-living-biomes (from ow/int-1222) · Status: done · Owner: Opus

## Today
- The biome map (`src/ow_biome.c`) places root hollow, mushroom grotto, flooded maze, ghost cellar, castle ruins, lava
  cave and the lava layer. The terrain generator (`src/ow_gen2.c`) never reads them, so caves all look the same.
- `OwDecorate` (`src/ow_decor.c`) computes lava, water, pipes, columns, stalks, floating blocks and coin rows.
  `OwWorldChunk` (`src/ow_village.c`) keeps only bushes, plants and Kingdom trees.

## Goal
Walking into each underground biome feels different at once: its own cave shape, blocks and obstacles, and lava or water
where it belongs. Creative choices are the implementer's, guided by BIOMES.md and STORY.md §2.

## Steps
1. **Shape and material** per biome, inside the generator's pure functions. Edges blend; ores, spawn, villages and
   outposts still work. Leave room in each for a stronghold of about 60 × 30 tiles.
2. **Lava and water as tiles.** Not mineable. Lava hurts over time and is escapable, not an instant kill. Water uses the
   game's own swimming if the engine allows it in this window; otherwise report what blocks it and leave water out.
   Liquids don't flow. Define what happens when a neighbour is mined or a block is placed in them.
3. **Dressing** that reads well: columns, stalks, pipes as scenery. Leave out what looks like clutter.
4. **Art.** Use the committed packs, or original tiles drawn in code. Nothing ROM-derived is committed.
5. **Existing worlds** change underground. Say so in the report; edits must still load.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests: same seed gives the same chunks, seams match across chunk
      edges, and each biome appears for at least 3 seeds.
- [ ] A frame of every biome viewed, plus a map picture of a wide slice. Nothing ROM-derived committed.
- [ ] Generator time measured before and after. Self-check 0 mismatches; online 8/9 to 3,600: 0 diverged.

## Review (Claude, 2026-12-22)
**Accept.** Merged with three fixes: enemies stand on ledges and stay out of liquids, torches stand on ledges, and a world loaded deep underground keeps the right sky. `make test` passes, self-check 0 mismatches, online 0 diverged on the merged build (0a19c42).
