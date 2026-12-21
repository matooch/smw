# 063 — Spike: slopes for grassland and cave

Phase: 9 · Depends on: 057 · Branch: ow/063-spike-slopes · Status: todo · Owner: Sonnet/Claude

## Question
SMW's grassland (tileset 7) and caves (tileset 3) use 45° and 22° slope pieces heavily (BIOMES.md). Which Map16
numbers are the slope pieces; which 8×8 tiles do they need (S7 estimates about 70); do grass and cave slopes fit in
FG4/FG3 next to the three families' cores; and how does the open world's autotile pick a slope? A slope piece
replaces a step where the surface changes by 1 row over 1 or 2 columns.

## Answer with
`spikes/S8-slopes.md`:
- the piece list (number, shape, which neighbours, collision behaviour: SMW slopes are special blocks, so check the
  `lm.c` remap does not flatten them);
- a tile budget;
- a prototype, behind `SMW_OW_SLOPES=1`, where generated hills use slopes and Mario walks up and down them (frames
  viewed);
- proposed build tickets.

No ROM-derived images in the repo.

## Pipeline note (Claude, 2026-12-21)
The generated packs have no slopes. List the slope and ceiling-slope pieces the game needs as a graphics request (TILESET_PIPELINE §9 format) in `docs/open-world/art-requests/`, so the art can be drawn in the same pipeline.
