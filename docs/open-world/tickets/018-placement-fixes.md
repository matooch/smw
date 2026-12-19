# 018 — Kinder placing

Phase: 2 · Depends on: 015 · Branch: ow/018-placement-fixes · Status: todo

## Goal
Placing works when Mario is near the target tile, not only flush against it. Dead or bubbled players don't block
placing.

## Context
- `OwBodyOverlapsTile` (`src/ow_aim.c`) uses the full 16-pixel body width, so a tile in front is often "inside" the
  body. SMW's real collision box for Mario is narrower: about x+2 to x+13 in his player clipping. Look it up in the
  player collision code and use the same numbers.
- Players that are dead or in a co-op bubble: find their state in `smw_rtl.c` and skip them in the overlap check.

## Files
- edit: `src/ow_aim.c/.h`, `tests/ow_aim_test.c`, `src/ow_edit.c`

## Acceptance
- [ ] No warnings, and `make test` passes, with new cases.
- [ ] In a scripted run, Mario standing 4 pixels from a wall gap can place into the gap in front.
- [ ] The §6 determinism run passes.

## Out of scope
Placing reach beyond adjacent tiles.
