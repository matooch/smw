# 061 — Collision and tile mapping by family range

Phase: 9 · Depends on: 058 · Branch: ow/061-family-collision · Status: todo · Owner: Qwen

## Goal
Every family ground piece collides as solid. Digging, the autotile read-back and the selector treat family pieces
exactly like their grassland twins.

## Context
- `src/lm.c` (`LmHook_ModifyMap16IDForSpecialBlocks`, about line 201): today a hard-coded 0x200-0x2FF range.
- `src/ow_level.c`: `OwMap16ToTile`, `OwAutotileAt`, `OwRetileAround`.
- `src/ow_edit.c`: `AimSolid` and the mine and place code.
- `src/ow_hud.c`: the selector's `SelSolid`.
- Use `OwFamilyPiece` (058).

## Files
- **edit:** `src/lm.c` (CRLF), `src/ow_level.c`, `src/ow_edit.c`, `src/ow_hud.c`
- **do not touch:** `smw_00.c`

## Spec
- **Collision:** `lm.c` remaps any `OwFamilyPiece` hit to 0x130, the same as the stock pieces.
- **Read-back:** `OwMap16ToTile` maps a family piece to the same tile id as its stock piece (top pieces read as
  grass, the rest as dirt). A later ticket gives families their own materials.
- **Re-tile:** `OwRetileAround` keeps a tile's family. It re-picks the piece and keeps the family page.
- **Sprites:** check that sprites standing on family ground use the same hook (`smw_01.c` about line 2080). If they
  don't, note it in the report; do not change sprite code.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] `SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18 SMW_OW_WALK=1 SMW_OW_SELFCHECK=1 SMW_OW_LOG=1`: Mario walks over cave
      ground with no respawn, digs a hole there (the hole is logged), and the self-check has 0 mismatches.
- [ ] A frame after digging into cave ground shows the re-tiled cave pieces, not grassland pieces (viewed).
- [ ] CRLF kept.

## Done (Claude, 2026-12-21)
Done by Claude after the owner cancelled the Qwen queue (ow/061-family-collision, on 058).
- **Collision:** the `lm.c` hook now asks `OwFamilyIsGround` / `OwFamilyPiece`, so both family pages (0x2xx and 0x3xx) collide as solid. The Map16 redirect also covers both pages. CRLF kept.
- **Already done by 057 and 058:** `OwMap16ToTile` reads family pieces as their stock tile, through `OwBiomeBase` → `OwFamilyPiece`. `OwRetileAround` keeps the column's family through `BiomeAt`, and dig and place go through those two.
- **Not changed:** the selector's `SelSolid` isn't on this chain yet (it's on the 042 branch); it will need the same read-back when the chains are merged.
- **Checked:**
  - the walk with `SMW_OW_BIOMECOL=18` and the self-check: 7 ok, 0 mismatches, no respawn;
  - script 3 with `SMW_OW_BIOMECOL=0` (all cave): 4 edits, and the frame at 290 shows the re-tiled ground in cave pieces with Mario standing on it;
  - `make test` passes.
- **Not checked:** sprites standing on family ground.
