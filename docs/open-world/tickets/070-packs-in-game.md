# 070 — Generated packs drawn in the game (3 looks)

Phase: 9 · Depends on: 066 (path decision), 067, 068, 069, 061, the merged chains · Branch: ow/070-packs-in-game · Status: todo · Owner: Sonnet

## Goal
Open-world ground draws from the generated packs instead of SMW pieces. On path A that is up to 3 packs, one per
palette row 1-3, in FG3/FG4. On path B it follows S9. Collision and mining don't change.
Read [TILESET_PIPELINE.md](../TILESET_PIPELINE.md) first (§1 layers, §5 discrepancies, §9 implementer rules).

## Spec (path A; adjust to S9 if B)
- **Rewrite `ow_family_gfx.c` (059/060):** the families come from `OwTerrainPack`, not from ROM GFX files. Castle
  stone goes away. Tile slots, CGRAM-only rows and the re-apply after palette copies stay as in 060.
- **Map16:** generalise 058 so each family page holds 141 frames (`page | frame`), each made from the pack's frame
  words, renumbered to the family's tile slot and given its row.
- **Choosing a frame:** `OwRetileAround` and `OwLoadWindow` use `OwBlobFrame` (069) for pack families, with the
  material from layer 1 and the pack from `OwMatDrawOf` (067).
- **Collision:** unchanged. 061's family check accepts every frame on a family page.

## Acceptance
- [ ] Frames of soil, stone and one ore together, viewed against the explorer at the same seed and coordinates.
- [ ] Self-check: 0 mismatches. Online 8/9: no divergence. Mining and placing work as on the base branch.
- [ ] With the pack file missing, the SMW pieces are back and there is a warning.
