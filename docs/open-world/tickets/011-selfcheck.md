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

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/011-selfcheck`, branched from `ow/007-x-input`.
Verdict: **accept** (7b2b1b9).
- How the check works:
  - Every 300 frames it saves a rollback state, records the next 60 frames' inputs, reloads, and replays those
    frames through `RtlRunCoopFrame` in rollback mode (no sound).
  - It then compares `CoopGameplayHash()`. A mismatch prints the frame and exits 1.
  - It replaces 006's one-shot snapshot test.
  - The env var is read once, so the per-frame cost without it is one compare.
- Results:
  - Idle `--open-world 1234` passes every check.
  - An injected random flip of `g_ow.selected[0]` is caught, with exit status 1.
- Limits, acceptable for a debug aid:
  - The live frames run through the normal frame path, while the replay uses the co-op frame path.
  - The extra-player input and `apu_port2` are sampled after each live frame.
  - Menu speed 2 is not handled.
- Owner to check once dig and place exist: play 2 minutes with the check on.
