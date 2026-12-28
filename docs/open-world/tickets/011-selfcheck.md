# 011 — `SMW_OW_SELFCHECK`: single-process determinism check

Phase: 1 · Depends on: 006 · Branch: ow/011-selfcheck · Status: todo

## Goal
With `SMW_OW_SELFCHECK=1`, every 300 frames the game saves a rollback state, runs 60 frames, reloads, re-runs the
same 60 frames with the same recorded inputs and compares `GameplayHash()`; a difference prints the frame and exits
non-zero. Catches determinism bugs without a network (WORKFLOW §6).

## Context
- `RtlSaveRollbackState`/`RtlLoadRollbackState` (`src/common_rtl.c:545`); rollback re-runs exist already in
  simultaneous play (`kCoopFrameRollback`, `src/main.c` loop near 1076) and suppress sound — reuse that path.
- `GameplayHash` is static in `coop.c`; expose it as `uint32 CoopGameplayHash(void)` in `coop.h`.

## Files
- edit: `src/main.c` (frame loop, behind the env var), `src/coop.c/.h` (export hash)

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `SMW_OW_SELFCHECK=1 ./smw --open-world 1234`, play 2 minutes digging/placing: no mismatch printed.
- [ ] Deliberately add `g_ow.selected[0] ^= rand()&1` inside the frame (temporary): the check reports a mismatch.
  Remove it.
- [ ] Without the env var: no behaviour or speed change.

## Out of scope
CI integration.
