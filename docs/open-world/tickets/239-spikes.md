# 239 — Spikes

Part of: 205 · Agent: Sonnet · Branch: ow/239-spikes · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "At the bottoms of some pits are spikes or lava."

## Files
src/ow_gen2.h, src/ow_world.h, src/ow_level.c, src/lm.c, src/ow_items.*, src/ow_edit.c, src/ow_mode.c, src/ow_pocket_draw.c, src/ow_console.c, tests

## Steps
1. New tile `kMatSpikes`, after kMatCoin and before kMatEnd in `OwMat`. Search every place that names kMatCoin, kMatLedge or kMatLava and decide for each whether spikes need a line: tile to Map16 and back (src/ow_level.c; choose
   an unused number and make sure both ways agree), passable or solid, what tools break it, light, map colour.
2. They are passable, stand on the ground, and hurt: in `OwInputDamage` (src/ow_mode.c), next to lava, `OwPlayerHurt(4)` when the player's feet or body are in a spikes cell and `timer_player_hurt` is 0. The usual time of
   safety follows. Riding a Yoshi: no harm.
3. A pick breaks them like stone, they drop 1 stone. Water and torches: not on spikes. Enemies are not hurt.
4. Look: original pixel art, 16 x 16, four grey points with a light left edge and a dark outline, clear at 50% zoom. Draw them in code where src/ow_pocket_draw.c draws ledges and posts.
5. The console can `give` or `set` one for tests if that is simple; otherwise a script places them with `OwApplyTile`.
6. Nothing generates them yet.

## Accept
- [ ] Unit tests that Map16 and back give the same tile, for all tiles.
- [ ] Runs: walk into spikes (log "ow hurt", 4 HP), break them with a pick. Pictures at 100% and 50% zoom.
- [ ] Self-check. A save with spikes set by a player loads again.
