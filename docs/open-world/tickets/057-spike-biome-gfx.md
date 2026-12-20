# 057 — Spike: biome graphics in one world

Phase: 9 · Depends on: — · Branch: ow/057-spike-biome-gfx · Status: done · **Owner: Claude or Sonnet, not Qwen**

## Question
SMW loads one tileset (four FG graphics files and their palettes) per level. Grassland, cave and flooded cave use the
same ground piece numbers and differ only in tileset. How does the open world show several biomes, with each
player's own camera possibly in a different one?

## Reference
A local graphics atlas (ROM-derived: never commit or copy into the repo) is at
`/Users/bigman/Github/smw-work/out/graphics-atlas/`; start with ATLAS.md. It holds every GFX file, all 512 Map16
blocks rendered per FG tileset, the palettes, the FG and sprite GFX tables, and the common vs tileset-specific Map16
ranges. Regenerate it with `tools/atlas/dump_atlas.py` in smw-work.

## Answer with
1. The VRAM layout of a level: which graphics files fill FG1-FG4 and BG for tilesets 0, 3, 9, 12, 8, 6, 5 and 1;
   where the port uploads them; and the palette rows each uses.
2. **Option (a), an open-world tileset:** how many families fit at once if each contributes only its ground pieces
   and a palette row; what the extract step would build; the Map16 remap per family. Prototype: draw cave rock next
   to grassland in one frame.
3. **Option (b), a swap at region boundaries:** the cost of re-uploading graphics and palettes mid-level, and the rule
   "swap only when no player's view shows the boundary". It breaks with per-player cameras in different regions;
   say how badly.
4. A recommendation, with a note `spikes/S7-biome-gfx.md`. Never commit ROM-derived graphics or screenshots.

## Review (Claude, 2026-12-20)
Sonnet agent (c7e2499 prototype, 6c59ee6 note). Verdict: **accept.** The note is copied to `spikes/S7-biome-gfx.md`.
- **Prototype verified:** `SMW_OW_BIOMEGFX=1 SMW_OW_BIOMECOL=18 SMW_SHOT=250:...` shows grass hills on the left and grey cave rock with its own top band and cliff edges on the right, in one frame.
- **Default unchanged:** with the variable off, the frame at 150 is byte-identical to 046's. CRLF kept in lm.c and smw_00.c; no warnings; `make test` ×10.
- **Key finding:** the limit is palette rows, not tiles. Only rows 1-3 can be ground families' own, so three biome looks at once. Every view shares one VRAM.
- **Recommendation:** option (a), an open-world FG3/FG4 tileset with three families. Next tickets, as the note proposes them (not written yet): 058 family table, 059 extract, 060 loader, 061 collision, 062 biome per column, 063 slopes spike, 064 PNG-to-3bpp encoder, 065 per-view copies.
- **Unverified:** sprites standing on family pieces; other users of palette row 3; tilesets 12/8/6/5/1 checked only from atlas data; the prototype palette write goes to `g_ram` (production must write CGRAM).
- The prototype code is a spike: don't merge it.
