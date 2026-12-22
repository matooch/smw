# 148 — Art for stations, furniture and doors

Phase: art · Depends on: 146, 147, 154 · Branch: ow/148-station-art · Status: accepted, merged · Owner: Codex

Read [ART.md](../ART.md) and `assets/art/STYLE.md` first; their rules on reference and copying apply. The icons of ticket 147
(`assets/art/items.txt`) set the colors and shapes: the placed block must look like its icon.

## Steps
1. List every placeable block that isn't terrain (stations, bed, chest, torch, lamp, door, ladder, table, chair, banner, glass,
   planks, brick, coal and castle stone) and how it is drawn today. Put the list in the report.
2. Original 16x16 art for each, as text pixel maps in `assets/art/` built into a C table like the icons. Shade it like the
   original's blocks: dark outline, light from the top left, 3-4 tones. Working stations have a small idle animation where one
   makes sense (furnace fire, pot steam), from the clock only.
3. Draw them where the blocks are drawn now, with the back wall or sky showing through the empty parts. Day, night and torch light
   work as before. Tile ids, collision and saves don't change.
4. Contact sheet at 1x and 6x in `/private/tmp/ow148-station-art/`. List the weakest five, redraw them once.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test that every block on the list has art.
- [ ] Copy check: 0 matches. No images committed.
- [ ] Frames of a furnished house by day and by night, and at 50% zoom, viewed.
- [ ] Self-check: 0 mismatches. The picture never changes game state.
