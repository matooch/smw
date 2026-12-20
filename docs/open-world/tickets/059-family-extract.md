# 059 — Extract the open-world ground tileset

Phase: 9 · Depends on: 058 · Branch: ow/059-family-extract · Status: todo · Owner: Sonnet/Claude

## Goal
At asset-extract time, build the open-world FG4 tile block and three palette rows from the user's ROM. The output goes
into `smw_assets.dat` only, never into the repo. The game then no longer decompresses a second FG file at runtime
(the prototype's scratch-copy trick).

## Context
- `assets/restool.py` and `assets/compile_resources.py` (the extractor); `assets/smw_assets.h`.
- S7, "Proposed layout". The atlas dumper (`smw-work/tools/atlas/dump_atlas.py`: `decomp`, `tile_3bpp`) shows how
  GFX files decode.

## Files
- **edit:** `assets/restool.py` or `assets/compile_resources.py`, `assets/smw_assets.h` (the new asset ids),
  `src/ow_level.c` (read the asset instead of decompressing GFX 1A)
- **do not touch:** the stock assets' layout

## Spec
- **New asset `kOwGroundTiles`:** 3bpp tile data for FG4 tiles 0x180-0x1FF, packed as in S7:
  - grassland core and band at the stock numbers;
  - cave core at 0x1C0;
  - third family at 0x1E0.
- **New asset `kOwGroundPalettes`:** 3 rows × 8 colours (BGR555): the families' ground colours.
- **Versioning:** old `smw_assets.dat` files without the new assets still work. Open-world mode then falls back to
  grassland only and prints one warning.
- **Documentation:** BUILDING.md tells the user to re-run the extractor.

## Acceptance
- [ ] Re-extracting works. The new assets exist and the stock ones are byte-identical (compare hashes).
- [ ] With `SMW_OW_BIOMEGFX=1`, the 057 frame looks the same (view it).
- [ ] With an old `smw_assets.dat`, the game runs and prints the warning.
- [ ] No ROM-derived bytes in any committed file (grep the diff for large hex or byte arrays).
