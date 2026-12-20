# 060 — Family loader: VRAM and CGRAM at level load

Phase: 9 · Depends on: 059 · Branch: ow/060-family-loader · Status: todo · Owner: Sonnet/Claude

## Goal
When `g_ow.active`, the level-load upload puts `kOwGroundTiles` into FG4 and writes the family palette rows into
CGRAM. The palette must not go through `g_ram` (`palettes_palette_mirror`), so graphics never touch simulation state
or the hash.

## Context
- S7 section 1 ("Where the port uploads", "Palettes").
- `UploadGraphicsFiles` and `BufferPalettesRoutines_Levels` in `src/smw_00.c`.
- The prototype writes the palette into the mirror in `g_ram`. Replace that.

## Files
- **edit:** `src/smw_00.c` (guarded hooks, CRLF), `src/ow_level.c`
- **do not touch:** anything when `!g_ow.active`

## Spec
- After the stock FG upload, copy the asset into VRAM words for tiles 0x180-0x1FF.
- After the stock palette upload, and again whenever SMW rewrites CGRAM from the mirror (find every place), write the
  3 family rows into CGRAM.
- `SMW_OW_BIOMEGFX` remains only as a debug switch for the column split until 062.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] The 057 frame is reproduced (viewed).
- [ ] Palette effects still look right: a frame after a hurt flash, and after a pause/unpause, keeps the cave colours.
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_OW_BIOMEGFX=1`: 0 mismatches.
- [ ] Online scripts 8/9 with the host only having `SMW_OW_BIOMEGFX=1`: no divergence. Graphics are outside the
      simulation, so this proves it.
- [ ] Outside open world, the normal game frames are byte-identical.
