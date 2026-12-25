# 225 — Caves look dug out of their own rock

Part of: 201 · Agent: Sonnet · Branch: ow/225-cave-walls · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_render.c, src/ow_pocket_draw.c, src/ow_pocket_draw.h, src/ow_terrain_render.c if needed. Drawing only.

## Facts
`TerrainRun` in src/ow_render.c fills the empty pixels of a cave cell with `OwPocketBackdrop(biome, wx, wy)`. Its `default` case is a violet checker: that is what the owner doesn't like. The biomes have their
own pattern and stay. `OwBackRock(seed, x, y)` (ticket 224) says which rock belongs there. `cells[][]` in src/ow_render.c remembers things per cell for a draw.

## Steps
1. `uint16_t OwRockBackdrop(int rock, int wx, int wy)` in src/ow_pocket_draw.c: original pixel texture, one colour set of three tones for each of dirt, stone, sand, clay, gravel, mud, snow, ice. Take the hue
   of the front tile (the pack's colours or `OwItem(id)` colours), about 45% of its brightness, and little contrast. Irregular lumps from `Hash(x >> 2, y >> 2)` and `Hash(x >> 3, y >> 3)` with a dark lower
   edge, not a grid and not a checker. It must be clear at a glance what is solid.
2. In `DrawTile` remember `OwBackRock` for cells that need it (when `Cave` would be true). In `TerrainRun`, use OwRockBackdrop where the biome is kBiomeIdCount and it isn't a stronghold part.
3. Next to solid tiles, shade the wall: the 3 pixels beside a solid neighbour are one tone darker.
4. Two rocks meet: let the edge follow the same noise by a few pixels, so that there is no straight line.
5. Above ground, houses, player-placed walls (`OwWallAt`) and strongholds stay as they are.

## Accept
- [ ] Pictures you have looked at: a tunnel dug in dirt, one in stone, a sand biome, snow, a natural cave, with a torch, at `SMW_OW_ZOOM=50` and 100. Say what you changed after looking.
- [ ] A picture on the surface is the same as before (`cmp`).
- [ ] The self-check hashes of a run are the same as before the change: nothing in the state changed.
