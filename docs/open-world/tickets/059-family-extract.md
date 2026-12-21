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

## Done (Sonnet, 2026-12-21)
Branch `ow/059-family-extract`, commit `4134973`. **Deviates from the ticket as the reviewer decided:** there is no ROM, so the build happens at **load time, in memory**, not at extract time. `smw_assets.dat`, `assets/restool.py` and `BUILDING.md` are untouched, and the "old assets.dat fallback" is moot.
- **New module `src/ow_family_gfx.c/.h`** (excluded from the ROM-free tests in the Makefile, since it includes game headers). `OwFamilyGfxTiles()` builds once and caches 64 tiles (FG4 0x1C0-0x1FF: cave core at 0x1C0, third family at 0x1E0) by decompressing the stock GFX file with `GraphicsDecompress` and expanding 3bpp to 4bpp (same expansion as `UploadGraphicsFiles_UploadGFXFile`). The g_ram decompress scratch (0xAD00) is saved and restored, so game state is untouched. `OwFamilyGfxPalette(f)` gives colours 2-7 of the family row, from the stock foreground palette via a new helper `OwFgPalette()` in `smw_00.c`.
- **Sources:** cave = GFX 1A + foreground palette 2 (tileset 3); third family = **forest/cloud**, GFX 1F + palette 5 (tileset 12). Both have the common ground pieces at FG4 0x180-0x19F on row 2 (spike S7, section 1). I chose forest over castle because castle is grey like the cave; forest ground draws as pale lavender cloud.
- **Grassland is not rebuilt:** its tiles stay in VRAM from the stock upload at the stock numbers (so only 64 tiles, not 128, are built), and its row-2 colours are the level's own palette.
- **Checked:** `make -j8` has no warnings; the cave frames (`SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18/0`, shot at 250) are byte-identical to the 057 prototype's, which proves the expansion; no byte arrays of ROM data in the source (only GFX file numbers and palette indices).
- **Not checked:** the forest tiles against the stock upload bit for bit (same code path as the cave; its frame looks right, see 060).

## Review (Claude, 2026-12-21)
Sonnet (4134973). Verdict: **accept with a follow-up.**
- **How it builds:** the family tiles and rows are built in memory at load, not by re-running the extract step, because no ROM is on disk. It uses the stock decompressor with `g_ram` 0xAD00 saved and restored, the same 3bpp → 4bpp expansion as the stock upload, and the palettes from the level-load tables (`OwFgPalette`). No ROM bytes are in the source.
- **Cave:** the frame at 250 with `SMW_OW_BIOMECOL=18` is byte-identical to the 061 build (re-checked).
- **Follow-up, third family:** GFX 1F with palette 5 draws as a near-white cloud that disappears against the sky (frame viewed, `SMW_OW_BIOMEFAM=2`). The forest's ground uses its own pieces (S6), so the stock FG4 0x180 core of that file is not forest ground. Pick a source whose core really is ground (for example castle, tileset 1, though it's grey like the cave), or draw original art and encode it with 064.
- **Fixed (2026-12-21, owner's pick):** the third family is now castle stone, tileset 1's GFX 0x18 with palette 3 (on the 060 branch). The frame with `SMW_OW_BIOMEFAM=2` shows grey-blue stone next to grass. The self-check has 0 mismatches.

## Pipeline note (Claude, 2026-12-21)
The generated original packs ([TILESET_PIPELINE.md](../TILESET_PIPELINE.md)) supersede the ROM-derived family tiles, including the castle-stone third family. Keep `ow_family_gfx.c` as the local test path; ticket 070 swaps its source for `OwTerrainPack` (068).
