# 132 — Save the coin block refill table

Phase: villages · Depends on: 127 · Branch: ow/132-refill-save (from ow/int-1222) · Status: done · Owner: Qwen

## Problem
127's table of hit coin blocks waiting for a refill (`g_ow.refill`, `src/ow_refill.h`) is in the rollback snapshot
and the hash, but not in the save file. After a save and reload, blocks hit before the save never refill.

## Steps
1. **Save it.** Write `g_ow.refill` (its `day`, `count` and the entries in use) into `world.dat`, next to the other
   world-level tables that 114/115 added (claims, raids). Read `src/ow_save.c` / `ow_save.h` / `ow_saveio.c` and
   follow exactly how the claims table is written and read.
2. **Version.** Bump the save version by one. Older saves still load, with an empty refill table. Follow how the
   last bump kept older versions loading.
3. **Test.** Extend `tests/ow_save_test.c`:
   - a round trip with 3 refill entries;
   - an older-version save that loads with `count == 0`.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] In-game: hit a coin block (`SMW_OW_FINDVILLAGE=1 SMW_OW_WALK=1 SMW_OW_LOG=1`, seed 7, stopping with
      `SMW_SHOT=400:...:quit`, which saves). Then start again from that save with
      `SMW_OW_CLOCK_JUMP=100:36000 SMW_OW_LOG=1` and no walk. The log shows "ow refill: coin block back at …". Put
      both log excerpts in the report.
- [ ] Self-check walk: 0 mismatches.

## Done and review (Qwen via the runner, Claude review, 2026-12-22)
c1222f3: the refill table in `world.dat`, save v11 (older versions still load), with a round-trip test. **Accept.**
- **My two-run check, seed 7:**
  - Run 1 logs "hit at 886,117 day 0" and saves.
  - Run 2 loads that save, with `SMW_OW_CLOCK_JUMP=100:36000`, and logs "back at 886,117 on day 1 (hit day 0)".
- Merged into `ow/int-1222`. `make test` passes, the walk self-check finds 0 mismatches, and the build is installed.
