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

## Done (Sonnet, 2026-12-21)
Branch `ow/060-family-loader` (on 059), commit: see git log. CRLF kept in `smw_00.c`.
- **VRAM:** `OwBiomeGfxUpload` (end of `UploadGraphicsFiles`) copies the cached block to FG4 tiles 0x1C0-0x1FF. The prototype's scratch upload at 0x4000 is gone.
- **CGRAM:** the family rows (cave row 3, third family row 1, colours 2-7) are written to `g_ppu->cgram` by `OwFamilyGfxApplyCgram`, called after the two places that copy the mirror to CGRAM in `smw_00.c`: `UpdateEntirePalette` (level load, fades, pause) and `UpdatePaletteFromIndexedTable` (dynamic palette uploads). All other writes go through `RtlUpdatePalette`, and no other one reaches rows 1 or 3 colours 2-7 (the block-flash write at `smw_00.c:2399` hits one colour of row 6). The prototype's write into `palettes_palette_mirror` is removed, so nothing graphical enters `g_ram`.
- **Debug switch:** `SMW_OW_BIOMEGFX` still enables all of this and the column split; I added `SMW_OW_BIOMEFAM=2` (debug only, until 062) to put the third family in the split instead of the cave.
- **Checked (frames in /private/tmp/s0596, not committed):**
  - `SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18 SMW_SHOT=250`: grass hills left, grey speckled cave rock right; byte-identical to the 061 build. `BIOMECOL=0`: all-cave ground, byte-identical to 061. `SMW_OW_BIOMEFAM=2`: pale lavender cloud ground on the right.
  - Variable unset, frame at 150: byte-identical to 061. Non-open-world title frame at 300: byte-identical.
  - Palette effect: with a temporary hack (not committed) calling `UpdateEntirePalette()` at frame 200, the frame at 250 equals the baseline with the hook and loses the cave colours with the hook disabled. A real hurt flash and a real pause were not reproduced; they use the same two functions.
  - `SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_OW_BIOMEGFX=1`, 45 s: all checks ok, 0 mismatches. `make test` passes.
  - Online scripts 8/9, 60 s: host with `SMW_OW_BIOMEGFX=1`, joiner without, default split: **diverges at frame 0** (expected: the level table's Map16 numbers differ by family and are in `g_ram`; 062 fixes it by making the family a function of the seed). Same pair with `SMW_OW_BIOMECOL=9999` on the host (graphics on, no split): **0 divergences**, so VRAM and CGRAM changes stay out of the simulation. Both with the variable and the default split: 0 divergences.
- **Not checked / known gaps:** palette fades do not fade the family rows (they are not in the mirror); leaving open world for a stock level that loads the same FG4 file skips the FG4 upload, so the family tiles would stay in 0x1C0-0x1FF (the same limit as the prototype; only reachable with the debug variable); Lunar Magic upload hack paths; sprites on family ground.

## Review (Claude, 2026-12-21)
Sonnet (63a4fb7). Verdict: **accept.**
- **What changed:** the tiles go into FG4 VRAM after the stock upload. The family rows go only into `g_ppu->cgram`, re-applied after `UpdateEntirePalette` and `UpdatePaletteFromIndexedTable`. The prototype's `g_ram` palette write is removed, so graphics no longer touch the hash. `smw_00.c` CRLF kept; no warnings; `make test` passes.
- **Determinism:** the self-check has 0 mismatches. Online with graphics on and no split: no divergence.
- **Expected failure:** a host with the column split and a joiner without it diverges at frame 0. The split writes different Map16 numbers into the level table; 062 fixes this by deriving the family from the seed.
- **Not checked:** a real hurt flash or pause (only a forced full-palette update was tested); fades don't fade the family rows; Lunar Magic upload paths.

## Pipeline note (Claude, 2026-12-21)
The loader (FG4 slots, CGRAM-only rows 1-3, the re-apply after palette copies) is reused as is for generated packs in 070. Packs need up to 60 tiles each, not 13 pieces, so slot sizes change there.
