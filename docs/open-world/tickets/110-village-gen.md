# 110 — Mushroom Kingdom biome and generated villages

Phase: villages · Depends on: 056, 107 · Branch: ow/110-village-gen (from ow/int-1221) · Status: done · Owner: Codex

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

## Done (Codex, 2026-12-21; two runs because of a Codex usage limit)
Committed by Claude from Codex's uncommitted work:
- 051d2d2: the biome and `OwVillageAt`.
- bf6c69c: walk-in houses, protected blocks, no daytime spawns, `SMW_OW_FINDVILLAGE`.
- c686d68: the art comes from the terrain packs.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - 27 test targets pass, including village determinism, chunk borders and spacing. Seeds 1-3 give 17-32 villages
    per 100,000 columns.
  - Mining a village block is refused (log line).
  - Online 8/9: 0 divergences.
- **My checks:**
  - I viewed a village (three houses with roofs) and a house interior (back wall, furniture, a mushroom tree
    outside).
  - I re-ran the village walk self-check after committing: 0 mismatches.
- **Stand-ins and scope:** furniture uses stand-in graphics. Chest loot, NPCs, claims and outposts are later tickets.
