# 006 — Open-world state in rollback snapshot and hash

Phase: 1 · Depends on: 004 · Branch: ow/006-ow-state · Status: todo

## Goal
All open-world state outside `g_ram` lives in one struct that is saved/loaded with rollback states and co-op
checkpoints and included in the gameplay hash, so later tickets only add fields.

## Context
- `src/common_rtl.c:545` `RtlSaveRollbackState`/`RtlLoadRollbackState` call `TransferRollbackState`; checkpoints use
  `TransferCoopState`. `SmwSimultaneousSaveLoad(struct SaveLoadInfo *sli)` (`src/smw_rtl.c`) is the pattern to copy;
  `SmwPlayerCtxSaveLoad` (`src/smw_players.c:73`) is another.
- `GameplayHash()` in `src/coop.c:210` hashes `g_ram` + SRAM.
- Tiles changed by dig/place are inside `g_ram` (tile table), so already covered.

## Files
- edit: `src/ow_mode.h/.c` (`typedef struct OwState { uint64_t seed; uint8_t active; uint8_t selected[4]; uint16_t dig_cooldown[4]; } OwState; extern OwState g_ow; void OwSaveLoad(struct SaveLoadInfo *sli); uint32_t OwHash(uint32_t h);`)
  replacing the loose `g_ow_active`/`g_ow_seed` from 004
- edit: `src/common_rtl.c` (call `OwSaveLoad` where `SmwSimultaneousSaveLoad` is called, only when active, so old
  campaign files still load), `src/coop.c` (`GameplayHash` folds in `OwHash` when active)

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes.
- [ ] Debug check: with `--open-world 1`, save rollback state, change `g_ow.selected[0]`, load → value restored
  (temporary code or a debug key; remove before commit or keep behind `SMW_OW_SELFCHECK`).
- [ ] Without `--open-world`, existing online simultaneous co-op still connects and plays (protocol unchanged here).

## Out of scope
Network transfer of the seed (ticket 009).

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/006-ow-state`, branched from 004's tip 9b7b985 while 004 is still being fixed.
Verdict: **accept** (a78e030 + review fix b428c1f).
- The agent converted `src/common_rtl.c`, `src/main.c` and `src/smw_00.c` from CRLF to LF (a 9,700-line diff).
  Claude restored CRLF in b428c1f; the real change is 75 lines across 6 files. **Rule for all tickets: keep each
  file's line endings.**
- `OwSaveLoad` and the `OwHash` fold run only when `g_ow.active`, so normal saves, checkpoints and hashes are
  unchanged. The fields are serialized one by one, so padding never enters the bytes. `booted` joined the struct;
  that's reasonable.
- `make -j8` has no warnings. `make test` ok ×3. `SMW_OW_SELFCHECK=1 ./smw --open-world 1` prints
  `ow selfcheck: snapshot ok`. Plain `./smw` runs cleanly.
- Not tested: a real online co-op link.
- Expect a text conflict with 004's fix in `src/ow_mode.c` when merging.
