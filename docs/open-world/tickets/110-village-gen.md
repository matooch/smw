# 110 — Mushroom Kingdom biome and generated villages

Phase: villages · Depends on: 056, 107 · Branch: ow/110-village-gen (from ow/int-1221) · Status: todo · Owner: Codex

## Goal
Read `docs/open-world/VILLAGES.md` (§1 and §4, using the defaults) and `QUESTIONS.md` V6 (default: a new surface
biome).
- Generation places surface villages in a new Mushroom Kingdom biome.
- Each village has walk-in houses with back walls, beds, chests and a crafting bench, on flattened ground.
- Cavern outposts (116) are out of scope.
- NPCs (111), coins in blocks (109) and settling (114) are out of scope. Only leave hooks for them: a village
  record with its bounds and house list.

## Spec
1. **Biome.** Add Mushroom Kingdom to the biome map (`src/ow_biome.c`, 055): gentle hills, mushroom trees (as
   decorations, 056), and a band of grassland climates.
2. **Village pass.** A structure pass after `OwDecorate`. It is pure and deterministic from (seed, x), like the rest
   of generator v2. It answers `OwVillageAt(seed, x)`: a village record or none.
   - About 1 village per 600-1,000 columns of the biome, each 40-80 columns wide.
   - Ground is flattened under the village.
   - 3-6 houses, 6-12 columns wide and 5-8 rows tall each, with a door frame (open), a back wall, a floor, a roof,
     a bed, a chest and a bench.
   - It must agree across chunk borders, because villages span chunks.
3. **New tiles.** These are new `OwMat`/`OwTile` values: plank wall, back wall, roof, door frame, bed, chest and
   bench.
   - Back walls are non-solid and drawn behind the player.
   - Village blocks are protected: mining them is refused (V2 default) until 114 adds claims.
   - For art, use SMW stand-in tiles now (list them, as 102 did) or terrain pack art if a fitting pack exists in
     `assets/ow_terrain.dat`.
4. **Enemy spawns.** No spawns inside village bounds by day (`src/ow_spawn.c`).
5. **Debug.** `SMW_OW_FINDVILLAGE=1` starts the player at the nearest village to the spawn.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Add tests: `OwVillageAt` is deterministic, a village is
      consistent across chunk borders, and spacing holds over 100,000 columns for 3 seeds.
- [ ] Frames of 2 villages (different seeds), and inside a house, are viewed and listed. Never commit them.
- [ ] Mining a village block is refused (log line). Self-check walk through a village: 0 mismatches.
- [ ] Online 8/9: 0 "diverged".
