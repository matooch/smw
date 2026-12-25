# 241 — Chasms: in the ground

Part of: 205 · Agent: Sonnet · Branch: ow/241-chasm-dig · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_village.c (`OwWorldChunk`), src/ow_chasm.*, src/ow_scene.c, src/ow_spawn_game.c, tests

## Steps
1. In `OwWorldChunk`, after `Settle` and before the strongholds, put `OwChasmTile` over the chunk, only when `OwWorldRules() >= 1` (ticket 229). The chunk above the rim gets air too: no tree, hill or plant stands over the hole
   except what ticket 242 adds.
2. `OwSurface2` does not change: it says where the ground would be. Find who uses it to stand something on the ground and would now stand in the air over a chasm: enemies (src/ow_spawn_game.c), the
   respawn search, wells, plants, raids, travel. Give each a check with `OwChasmAt`; leave alone what the distances of ticket 240 already exclude.
3. Falling into a chasm with spikes or lava must kill or hurt as those tiles do. Nothing special for the pit itself.
4. Enemies on the ground turn around at its edge or fall in and are gone; no new ones appear over it.

## Accept
- [ ] Test: with rules 0 the hash of the chunks over 10,000 columns is what it was before this ticket. With rules 1 only columns of chasms (and their border) differ.
- [ ] Pictures of three chasms with different floors. A run where the player falls in: spikes, lava, water.
- [ ] Self-check runs near one, solo and two players.
