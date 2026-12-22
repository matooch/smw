# 134 — Merge the 128-131 chain into int-1222

Phase: integration · Branch: ow/int-1222 (worktree /Users/bigman/Github/smw-ow-1222) · Status: done · Owner: Codex

## State
`ow/int-1222` has 127 (coin block refill) and 132 (refill table in `world.dat`, save v11) on top of the commit the
128 chain started from. The merge of `ow/131-house-chests` (128 → 129 → 130 → 131) is **in progress with
conflicts** in `src/ow_save.c`, `src/ow_save.h`, `src/ow_zones.c` and `tests/ow_save_test.c`. Both sides extended
the save format and the zone blob:
- 127/132: the refill table;
- 131: chests; 129's plants and 130's smith state, if they touch them.

## Steps
1. **Save format.** Resolve the conflicts into **one** save version, above both sides' numbers. All older versions
   keep loading (an empty refill table, no chests).
2. **Zone blob.** `ow_zones.c` must carry both the refill table and the chest table, in the size check, the copy and
   the hash.
3. **Tests.** Merge the save tests from both sides.
4. **Run:**
   - scripts 24 (sleep), 25 (cut), 26 (smith) and 27 (chests);
   - the 132 two-run refill check (seed 7: walk to frame 400 and save, then reload with
     `SMW_OW_CLOCK_JUMP=100:36000`);
   - online 8/9 at a village, same env on both machines, to frame 3,600.

## Acceptance
- [ ] No conflict markers. `make -j8` (no warnings) and `make test` pass.
- [ ] The scripts above all work, with 0 self-check mismatches.
- [ ] Online: 0 "diverged".

## Done and review (Codex, Claude review, 2026-12-22)
Codex resolved the conflicts into one save version (v12), and Claude committed it as 045c82e. **Accept.**
- **Codex's checks:** 36 tests pass; scripts 24-27 work; the two-run refill check works; online to 3,600 gives 0
  divergences.
- **My check:** walk self-check: 0 mismatches.
- **Installed** (045c82e).
