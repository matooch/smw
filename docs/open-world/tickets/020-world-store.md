# 020 — A world wider than the window, with stored edits

Phase: 2 · Depends on: 014 · Branch: ow/020-world-store · Status: todo

## Goal
- The world is 2,048 columns × 27 rows: four windows wide, generated per column from the seed.
- Edits outside the current window are kept in a store that is snapshotted and hashed.
- The window can be loaded at any column offset.

## Context
- `OwGenWindow(seed, out)` (`src/ow_gen.c`) makes columns 0–511. Generalise it to `OwGenColumns(seed, x0, w, out)`,
  so column x is the same whichever window it is made in. Keep `OwGenWindow` as a wrapper, and keep the existing
  test hashes for x0 = 0 unchanged.
- The window's tiles live in `g_ram` (level table), so they are already snapshotted. The store holds only the
  columns outside the window.
- Height stays 27 rows: SMW horizontal levels are 27 rows. Taller worlds are an owner question, QUESTIONS G6.

## Spec
- `OwWorldEdits`: a sorted array of {uint16 x, uint8 y, uint8 tile} that differ from generation, with at most
  16,384 entries. It lives in `g_ow` or a sibling struct with the same snapshot and hash treatment. Save and load
  only `count` entries, plus the count.
- `g_ow.window_x0` is the first world column in the window.
- `OwFlushWindow()`: diff the window against generation and write its edits into the store, replacing old entries
  for those columns.
- `OwLoadWindow(x0)`: generate the columns, apply the store's edits for that range, and write the level table
  through `OwFillLevelTable`'s path.
- Pure parts in `src/ow_store.c`, with `tests/ow_store_test.c`: insert, replace, range query, cap behaviour (when
  full, the edit is refused and dig/place is refused too).

## Files
- create: `src/ow_store.c/.h`, `tests/ow_store_test.c`
- edit: `src/ow_gen.c`, `src/ow_world.h`, `src/ow_level.c`, `src/ow_mode.h/.c`

## Acceptance
- [ ] No warnings, and `make test` passes, with the old gen hashes unchanged.
- [ ] Debug: `SMW_OW_X0=512` boots into the second window, and a `SMW_SHOT` PNG differs from x0=0.
- [ ] Round trip in a test or script: edit, flush, load another window, load back; the edits are present.
- [ ] The §6 determinism run passes.

## Out of scope
Moving the window during play (021).

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/020-world-store` (ad2a69a). Verdict: **accept.**
- `make -j8` gives no warnings, `make test` is ok ×5, and line endings are kept.
- The world is 2,048 columns, built with `OwGenColumns`; the old gen hashes are unchanged.
- The store is pure (`ow_store.c`) and tested: round trip and cap.
- `window_x0` and the used edit entries are saved and hashed.
- Self-check is clean at x0=0 and x0=512, and the two-instance run has no divergence.
- Follow-ups:
  - `OwEditRoom` regenerates and diffs the whole window on every edit. That's fine at the 12-frame cadence, but 021
    should keep a cheaper count.
  - `SMW_OW_X0` is host-only debug: the joiner doesn't receive it.
  - The window's own walls at 510–511 are gone until 021.
