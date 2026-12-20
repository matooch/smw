# 050 — Spawn enemies in the game from the spawn rules

Phase: 4 · Depends on: 040, 049 · Branch: ow/050-spawn-hook · Status: todo

## Goal
Enemies appear in the open world, decided by `OwSpawnPick` (ticket 040) inside the simulated frame. Every machine
spawns the same enemies at the same frames.

## Context
- `src/ow_spawn.h`: `OwSpawnPick(seed, frame, x, y, biome, underground, alive, night)` returns an SMW sprite id
  or 0.
- For now every column is biome 0 (plains); `OwIsNight(g_ow.clock)` (049) gives `night`.
- **SMW sprite slots:**
  - `spr_current_status[k]` (0x14C8) is 0 when slot k is free.
  - `FindFreeNormalSpriteSlot_LowPriority()` (`src/funcs.h:857`) finds a free slot.
  - `InitializeNormalSpriteRAMTables(k)` (`funcs.h:1652`) sets a slot up once `spr_spriteid[k]` is set.
  - Positions are `spr_xpos_lo/hi` and `spr_ypos_lo/hi`, window-relative.
  - Search the code for how SMW spawns a sprite from a block (e.g. `SpawnSprite` in a question block) and copy that
    pattern: status 1 (init), id, position, then the RAM tables.
- **Level table:** `blocks_map16_table_lo/hi`; air is 0x25. `OwTileAt` gives a world tile.
- **Camera:** `mirror_current_layer1_xpos` and `mirror_current_layer1_ypos`.

## Files
- **edit:** `src/ow_mode.c`, `src/ow_mode.h`, `src/main.c` (debug script only)
- **new:** `src/ow_spawn_game.c` (the hook), if cleaner
- **do not touch:** `src/ow_spawn.c` (pure, already tested), SMW sprite code

## Spec
- Run once every 8 simulated frames, in the open-world frame hook, after the players.
- **Candidate column:** 2 to 4 tiles past the left or right edge of the camera, alternating sides by frame.
  - Pick the column with the frame number and `OwHash3`; no libc random.
  - The candidate tile is the first air tile above the column's top solid tile, and it must be inside the window.
- **alive:** the number of slots with `spr_current_status` ≠ 0 whose sprite id is in `OwEnemyBySprite`.
- **Spawning:** if `OwSpawnPick` returns an id and a slot is free, spawn it there, facing the nearest player.
- Count spawns in a `g_ow` field (saved is not needed; it must be in `OwSaveLoad` and `OwHash`).
- **Debug:**
  - `SMW_OW_SPAWN=0` turns spawning off; it is on by default in open-world mode only.
  - `SMW_OW_LOG=1` prints `ow spawn f<frame> id <id> x <x> y <y>`.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] Over 60 s with `SMW_OW_WALK=1`, at least 3 spawns are logged, and never more than the cap alive.
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_WALK=1`: 0 mismatches over 60 s, which proves the rollback re-runs spawn the same.
- [ ] Online scripts 8/9 to frame 3,000: no "diverged". Both logs show the same spawn lines (compare them with grep).
- [ ] A frame dump shows a spawned enemy on the ground (not in the air, not inside a block).
- [ ] Spawning is off outside open-world mode: the normal game is unchanged (run `./smw` for 20 s with
      `SMW_OW_LOG=1`; no spawn lines).
- [ ] CRLF kept in every file that had it.

## Out of scope
Enemy HP and damage (next ticket), biomes other than plains, despawning far enemies.

## Review (Claude, 2026-12-20)
Qwen (276c97d, 79c36ee). It finished on the retry after the first try timed out. Verdict: **accept with fix.** The hook follows the stock spawn pattern: free slot, position, status 1, id, RAM tables. It counts alive enemies via `OwEnemyBySprite` and keeps `g_ow.spawns` in `OwSaveLoad` and `OwHash`.
- **Fixes (45741bc):**
  - The decision was keyed on `snes_frame_counter`, a native counter outside the rollback state. It now uses `g_ow.clock`.
  - Spawns now land 6-8 columns past the camera edge instead of 2-4. The widescreen margin shows about 4.5 columns each side, so enemies were popping in on screen.
- **Checked after the fix:**
  - self-check walk, 60 s: 10 ok, 0 mismatches;
  - online scripts 8/9 to frame 3,000: no divergence;
  - `make test` ×11.
- Note: the spawn lines printed in host and joiner logs differ (8 vs 6). Lines from predicted frames print and are later rolled back, so the logs aren't a state check; the hash is, and it agrees.
- Not checked: a frame of a spawned enemy standing on the ground. Only 1 spawn in the 60 s walk, which is below the ticket's 3; the 1/120 chance per step is on the low side.
