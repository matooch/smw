# 041 — Place only next to a block

Phase: 5 · Depends on: 037 · Branch: ow/041-place-adjacent · Status: todo

## Goal
X places a block only where it touches an existing solid tile (left, right, above or below), as in Minecraft and
Terraria. No more blocks floating in the air.

## Context
- Placing is in `OwPlayerEdit` (`src/ow_edit.c`, after 037 X only places). The tile is solid when it is not air
  (0x25 in the level table, as the code checks today). Reuse that check.
- Edges of the window: a neighbour outside the level table counts as not solid.

## Files
- edit: `src/ow_edit.c`, `src/ow_aim.c/.h` (a pure helper), `tests/ow_aim_test.c`
- do not touch: everything else

## Spec
- **Pure helper.** `bool OwHasSolidNeighbour(bool l, bool r, bool u, bool d)`, or a version that takes a callback /
  a 3x3 mask, whichever reads better. Test it.
- Placing at the aim tile needs the tile to be air **and** at least one of its 4 neighbours to be solid. Otherwise
  nothing happens.
- With `SMW_OW_TRACE`, print `ow place refused (no neighbour)`.

## Acceptance
- [ ] No warnings, and `make test` passes with the helper tests.
- [ ] A scripted run (script 6, the placing script, or a new case) shows a place next to the ground succeeding and a
      place in mid-air refused. Show the trace lines.
- [ ] `SMW_OW_SELFCHECK=1` during that script prints only "ok" lines.

## Out of scope
Changing the aim.

## Review (Claude, 2026-12-20)
Qwen (9286505, 79da865). Verdict: **accept.** Pure `OwHasSolidNeighbour` with tests. Script 13 places next to the ground and refuses a place mid-jump with no neighbour.
- I merged ow/037-dig-hardness (my 037 fixes and 036's save fix) into ow/041-place-adjacent (08edc55) and resolved the script conflict in main.c (CRLF kept).
- Whole chain checked: self-check walk 8 ok/0 mismatches; online scripts 8/9 to frame 2,400 with no divergence; `make test` ×11.
- **042 started from 79da865, before this merge:** merge ow/041-place-adjacent into it when reviewing 042.
