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

## Review (Claude, 2026-12-19)
A Sonnet subagent did this on `ow/018-placement-fixes` (c240501, b9025c6), on top of 015. Verdict: **accept, with
one fix of mine.**
- The body box is now SMW's real Mario clip box (`smw_03.c:3414`, 272–273): x+2..x+13, with the height by power-up.
  Bubbled, dead and dying players are skipped.
- On its own that gained only 2 px, because the front aim (`(x+8)>>4 ± 1`) still pointed into the body in 5 of 16
  positions.
- My commit aims at the first tile fully past the clip box: `((x+13)>>4)+1` facing right, `((x+2)>>4)-1` facing
  left. A new test checks every x from 32 to 1023, both facings: the target is never in the body and is always the
  adjacent tile.
- `make test` passes, there are no warnings, and the self-check is clean. Sonnet's two-instance run had no
  divergence.
- Owner: check whether digging into a wall still feels right with the new aim.
