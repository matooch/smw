# 057 — Spike: biome graphics in one world

Phase: 9 · Depends on: — · Branch: ow/057-spike-biome-gfx · Status: todo · **Owner: Claude or Sonnet, not Qwen**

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
