# 064 — Original art encoder: PNG to SNES 3bpp tiles

Phase: 9 · Depends on: — · Branch: ow/064-gfx-encode · Status: todo · Owner: Qwen

## Goal
Let original, hand-drawn tiles replace ROM tiles in the open-world slots (S7, recommendation). This ticket builds the
encoder only.

## Context
- The SMW 3bpp tile format is 24 bytes per 8×8 tile: planes 0 and 1 interleaved per row (16 bytes), then plane 2 per
  row (8 bytes).
- The local `smw-work/tools/atlas/dump_atlas.py` (`tile_3bpp`) decodes it; read it for reference, but do not copy
  any data from it.
- The input is an indexed PNG, 128 px wide (16 tiles per row), with colour indices 0-7.

## Files
- **new:** `tools/gfx_encode.py` (Python 3 standard library only; write a minimal PNG reader for 8-bit indexed PNGs
  with zlib), `tests/gfx_encode_test.py`
- **edit:** `Makefile`: `make test` also runs the Python test if `python3` exists
- **do not touch:** game code

## Spec
- `gfx_encode.py in.png out.bin`: encodes all tiles, row by row. Errors on an index above 7, or a width or height not
  a multiple of 8.
- `--decode in.bin out.png`: the inverse, for round trips.
- **Test:** build a small indexed PNG in code (a synthetic pattern, no ROM data), encode, decode, and check equal;
  plus a hand-computed known tile (for example, all index 5 gives planes 0 and 2 all 0xFF and plane 1 all 0x00).

## Acceptance
- [ ] `make test` passes, including the Python test.
- [ ] No ROM data or ROM-derived images committed. Test images are generated in code.

## Done (Claude, 2026-12-21)
Done by Claude after the owner cancelled the Qwen queue (ow/064-gfx-encode, from feat/open-world).
- **The tool:** `tools/gfx_encode.py` (standard library only). It reads 8-bit indexed or greyscale PNGs, all five filter types, without interlacing. `in.png out.bin` encodes 8×8 tiles row by row into 24-byte 3bpp. `--decode in.bin out.png` writes a 16-tile-wide sheet with a grey palette. It errors on an index above 7 or a size that isn't a multiple of 8. The bit layout is the inverse of the atlas dumper's `tile_3bpp`.
- **The test:** `tests/gfx_encode_test.py` covers the hand-computed tiles (all 5 sets planes 0 and 2; a single pixel of 6), a round trip PNG → bin → PNG of a generated 32-tile pattern, and both error cases. Nothing in it is ROM data.
- **`make test`:** runs the test when `python3` exists. Makefile CRLF kept.
