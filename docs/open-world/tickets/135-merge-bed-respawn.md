# 135 — Merge 133 (bed respawn) into int-1222

Phase: integration · Branch: ow/int-1222 (worktree /Users/bigman/Github/smw-ow-1222) · Status: done · Owner: Codex

## State
The merge of `ow/133-bed-respawn` into `ow/int-1222` is in progress, with conflicts in `src/ow_mode.c`,
`src/ow_save.c`, `src/ow_save.h` and `tests/ow_save_test.c`. Both sides call their save format **v12**:
- int-1222: the refill table, chests and the rest (ticket 134);
- 133: a per-player bed respawn point in the player records.

## Steps
1. **One version.** Resolve into **v13**, carrying both sides' data. v12 saves from either side can't both be read
   as v12, so prefer int-1222's v12 layout (it's the installed build). Load 133's v12 only if that's easy; otherwise
   say so. All older versions keep loading.
2. **`ow_mode.c`.** Keep both sides' respawn logic in this order: claimed house (114), then the bed point (133),
   then the world spawn. Death also ends sleep (126).
3. **Tests.** Merge both sides' save tests.
4. **Run:**
   - script 24 with `SMW_OW_KILL=600` and no claim: the log shows "respawn p0 bed";
   - script 19 (claim, kill): the log shows "respawn p0 home";
   - scripts 25-27;
   - online 8/9 at a village, same env, to 3,600.

## Acceptance
- [ ] No conflict markers. `make -j8` (no warnings) and `make test` pass.
- [ ] The scripts above work with 0 self-check mismatches. Online: 0 "diverged".

## Done and review (Codex, Claude review, 2026-12-22)
Codex resolved the conflicts into save v13 (respawn order: house, then bed, then spawn), and Claude committed the
merge. **Accept.**
- **Codex's checks:** 36 tests pass. Scripts 19 and 24-27 show "respawn p0 bed", "respawn p0 home", the cut, the
  smith and the chest, with 0 mismatches. Online to 3,600: 0 divergences.
- **My check:** walk self-check: 0 mismatches.
- **Installed.**
