# 072 — Generator v2 in the game (deep world, all 15 materials)

Phase: 3b/9 · Depends on: 054, 055, 056, the vertical re-base · Branch: ow/072-gen2-in-game · Status: to scope (Claude) · Owner: Sonnet

## Goal
Replace the old 2,048-wide `ow_gen.c` window fill with `OwGenChunk` (generator v2), so materials 4-15, depth and
biomes appear in play. Until this lands, only grass, dirt and stone exist in the game (TILESET_PIPELINE §5, item 1).
This replaces the README's "Generator v2 in the game" row. Scope the vertical window and re-base first, or cap the
playable depth to the 27-row window.
