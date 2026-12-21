# 058 — Ground family table (pure)

Phase: 9 · Depends on: 057 · Branch: ow/058-family-table · Status: todo · Owner: Qwen

## Goal
Turn spike 057's prototype mapping into a tested, pure module. A **ground family** is one biome look: grassland,
cave, and a third (forest or castle). Each family has a Map16 page, a tile range and a palette row (S7, "Proposed
layout"). Up to 3 families are on screen at once.

## Context
- `spikes/S7-biome-gfx.md`, sections 2 and 3.
- The prototype is in `src/ow_level.c` (`OwBiomeMap16Words` and the `SMW_OW_BIOMEGFX` block near line 64).
  This branch starts from it.
- **Family Map16 number:** `0x200 + 0x100*(f-1) + (piece & 0xFF)`, where f is 1-based and family 0 is grassland at
  the stock numbers.

## Files
- **new:** `src/ow_family.c`, `src/ow_family.h`, `tests/ow_family_test.c` (pure: no game headers). Note:
  `ow_biome.c` is taken by ticket 055.
- **edit:** `src/ow_level.c` (call the module instead of the inline math; behaviour unchanged), `Makefile` (only if a
  pure file needs listing for the test build)
- **do not touch:** `lm.c`, `smw_00.c`

## Spec
- `typedef struct { uint16_t page; uint16_t tile_base; uint8_t row; } OwFamilyDef;` with
  `const OwFamilyDef *OwFamily(int f)`:
  - f 0: grassland, stock tiles 0x180, row 2;
  - f 1: cave, page 0x200, tiles 0x1C0, row 3;
  - f 2: third family, page 0x300, tiles 0x1E0, row 1.
- `uint16_t OwFamilyMap16(int f, uint16_t piece)`: the family's number for a stock ground piece (03F, 100, 145-14F).
  Family 0 returns the piece unchanged.
- `bool OwFamilyPiece(uint16_t m16, int *f, uint16_t *piece)`: the inverse. False for anything that is not a family
  ground piece.
- `void OwFamilyWords(int f, const uint16_t base[4], uint16_t out[4])`: a tile word's tile number moves from
  0x180-0x19F to the family's range, and its palette bits (bits 10-12) are set to the family row. Words outside
  0x180-0x19F pass through unchanged.

## Acceptance
- [ ] No warnings, and `make test` passes. The new test covers:
  - a round trip for every piece × family;
  - the words transform (tile range, palette bits, pass-through);
  - no family number equals a stock block number in 0x000-0x1FF.
- [ ] Behaviour unchanged: with `SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18 SMW_SHOT=250:/private/tmp/x.bmp:quit`, the
      frame is byte-identical to the prototype's (build the parent commit, dump the same frame, `cmp`). Without the
      variable, the frame at 150 is byte-identical too.
- [ ] CRLF kept.

## Done (Claude, 2026-12-21)
Done by Claude after the owner cancelled the Qwen queue (ow/058-family-table).
- **New module:** `src/ow_family.c` and `.h`, pure, with `OwFamily`, `OwFamilyIsGround`, `OwFamilyMap16`, `OwFamilyPiece` and `OwFamilyWords`.
- **Prototype rewired:** `ow_level.c`'s 057 code now calls the module instead of its own maths. `SMW_OW_BIOMEROW` is removed, since the row comes from the table.
- **Tests:** `tests/ow_family_test.c` covers the round trip for all 13 pieces × 2 families, that no family number falls in 0x000-0x1FF, rejection of non-ground numbers, and the word transform (range, row, flip bits kept, pass-through). `make test` passes, and the build has no warnings.
- **Behaviour unchanged:** the frames with `SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18` at 250, and with the variable off at 150, are byte-identical to the 057 build.
