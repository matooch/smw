# 149 — Art for crops and tilled soil

Phase: art · Depends on: 147, 162 · Branch: ow/149-crop-art · Status: accepted, merged · Owner: Codex

Read [ART.md](../ART.md) and `assets/art/STYLE.md` first; their rules on reference and copying apply. Ticket 162 draws temporary markers in
`DrawPlots` (`src/ow_hud.c`). They are drawn over the players and look the same until ripe.

## Steps
1. Original art as text pixel maps in `assets/art/`, built into a C table: soil dry, wet and with compost; for each of the seven
   crops a sprout, a growing and a ripe picture, up to 16x32. Each crop has its own silhouette from the growing stage on.
   Ripe crops match their icon from ticket 147.
2. Draw them in the terrain pass (`src/ow_render.c`), so players and enemies walk in front, day and night tint them, zoom is exact,
   and hills show behind them. Remove `DrawPlots`.
3. Ripe crops sway a little, from the clock only.
4. Contact sheet at 1x and 6x in `/private/tmp/ow149-crop-art/`. List the weakest five, redraw them once.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Copy check: 0 matches. No images committed.
- [ ] Frames of all crops and stages by day, by night, at 50% zoom, and with a player walking in front, viewed.
- [ ] Script 54 alone with self-check and online (54/54): 0 mismatches, 0 diverged.
