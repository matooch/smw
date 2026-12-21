# 062 — The biome decides the family, per world column

Phase: 9 · Depends on: 055 (biome map), 060, 061 · Branch: ow/062-family-per-column · Status: todo · Owner: Sonnet/Claude
(**needs the generator chain and the family chain merged first**)

## Goal
The ground family of each column comes from the biome map (055) at its **world** column, not from a debug window
column. It stays put when the window re-bases. It is a render-only overlay: the edit store and the snapshot never see
it.

## Spec
- `OwLoadWindow`, `OwRetileAround` and the re-base shift pick a family from `OwSurfaceBiome(seed, world_x)` (and
  pockets from `OwBiomeAt` once caves are in the game).
- At most 3 families: map each biome to one of them; extra biomes reuse a family until a palette swap exists.
- **Boundary rule:** where two families meet, the boundary column uses wall pieces of the family on each side (a cave
  wall against grass).
- **Determinism:** the family follows from seed and position only, so every machine agrees. The Map16 numbers in the
  level table do differ by family, and the level table is in `g_ram`, so they are simulation state. Make sure every
  machine writes the same numbers (same seed), and check it with the online test.

## Acceptance
- [ ] Walking across a biome boundary shows the family change at the same world column after a re-base (frames
      before and after, viewed).
- [ ] Self-check, 0 mismatches. Online 8/9 across a boundary: no divergence.

## Pipeline note (Claude, 2026-12-21)
The biome → look rule is now "biome skin over body materials" (TILESET_PIPELINE §5, QUESTIONS G13, `OwBiomeSkin` in 067). Material blending is no longer unexplored: it exists in `smw-work/tools/terrain/blend.js` and comes to the game in 073. Start 062 after 070 so it picks packs, not ROM families.
