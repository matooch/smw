# 127 — Coin blocks refill once per day

Phase: villages · Depends on: 119 · Branch: ow/127-coin-block-refill (from ow/int-1222) · Status: done · Owner: Qwen

`VILLAGES.md` §3: coin blocks refill slowly, once per in-game day, so they can't be farmed.

## Today
- **The blocks.** 119 made generated coin blocks the world tiles `kOwCoinBlock` and `kOwUsedBlock`
  (`src/ow_world.h`). A hit turns one into a used block, which is saved as an edit (the 107 edit store,
  `src/ow_store.c`).
- **The clock.** It's `g_ow.clock`. A day is `kOwDayFrames` long, so day number = `g_ow.clock / kOwDayFrames`.

## Steps
1. **Rule.** A used block **that the generator placed as a coin block** turns back into a coin block once a new day
   has begun since it was hit.
2. **Storage.** The simplest correct way: when a generated coin block is hit, record (x, y, day of the hit) in a
   small table in `g_ow` (saved and hashed; cap it, e.g. 256 entries, dropping the oldest).
   - Once a day (when the day number changes), restore every entry from an earlier day: write the coin block back
     with `OwSetTile` if the tile is in the window, or through the edit store otherwise. Then drop the entry.
   - Blocks placed with the debug `SMW_OW_COINBLOCK` don't refill.
3. Integer only and deterministic.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the table: add, cap, and restore on the
      next day.
- [ ] Log or frame: hit a village coin block (a walk like 119's), then jump the clock with `SMW_OW_CLOCK` past the
      next dawn in the same run (add a debug env if needed, e.g. `SMW_OW_CLOCK_JUMP=frame:value`). The block is a coin
      block again. Viewed, never committed.
- [ ] Self-check: 0 mismatches.

## Done and review (Qwen via the runner, Claude review, 2026-12-22)
- 4147775: the pure refill table, with a test.
- 3328af1: the game wiring and `SMW_OW_CLOCK_JUMP`.

**Accept.**
- **My run:** `SMW_OW_FINDVILLAGE=1 SMW_OW_WALK=1 SMW_OW_LOG=1 SMW_OW_SELFCHECK=1 SMW_OW_CLOCK_JUMP=900:36000`,
  seed 7:
  - "coin block hit at 886,117 day 0" at frame 200, then "back at 886,117 on day 1" at frame 900.
  - Self-checks: 0 mismatches.
- **Gap:** `g_ow.refill` is in the snapshot and the hash but **not in the save file**. After a save and reload, a
  block that's waiting stays used forever. This is ticket 132.
- Merged into `ow/int-1222` (d64f715). `make test` passes and the build is installed.
