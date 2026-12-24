# 201 — Caves look dug out of their own rock

Phase: looks · Depends on: 196 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md), then ART.md and tickets 076 and 118

**Owner:** "Backgrounds in mining/underground need to be made to look more like rock, or similar to the tile it was."

## Do
- Behind an open cell underground, draw a back wall that is the material that is or was generated there (stone, dirt, sand, ice, castle and
  biome rock), darker and with less contrast than the solid tile, so it is clear at a glance what is solid. A dug block shows its own
  material's wall. Ores show plain rock behind. Above ground nothing changes.
- Use the same texture rules as the front tiles, with an offset pattern so that it isn't the front tile dimmed in a grid; soft shade along
  the edge next to solid blocks. Player-placed walls (`OwWallAt`) still cover it.
- Deep caverns keep their backdrop where it is a real open cavern; near its walls the rock wall blends in.
- Start in src/ow_render.c, src/ow_terrain_render.c and src/ow_pocket_draw.c. Render only: nothing enters the state or hash.
- Daylight and depth tint, torches and split-screen panes still work on it.

## Accept
- Pictures at 100% and 50% zoom: a fresh tunnel through dirt then stone, a sand biome, ice, Root Hollow, a flooded maze, a cavern, a lit
  torch, and night. Judge each against the owner's words and say what you changed after looking.
- The frame hash of the game state is the same as before. Frame time at most 0.5 ms more.
