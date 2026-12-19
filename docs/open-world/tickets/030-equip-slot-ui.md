# 030 — Equip slot in the inventory screen

Phase: 3 · Depends on: 029 · Branch: ow/030-equip-slot-ui · Status: todo

## Goal
The L+R inventory screen shows an equip cell under the grid. Dropping a held power-up on it equips it; picking it up
unequips it.

## Context
- Screen logic is pure in `src/ow_inv.c`: `OwInvCursor` (8 columns x 4 rows, wrapping) and `OwInvPick` (Y). Drawing is
  `OwInvUiDraw` in `src/ow_hud.c`. Tests: `tests/ow_inv_test.c`.
- `equip`, `OwItemPowerUp` and the power-up item ids come from ticket 029.

## Files
- edit: `src/ow_inv.h/.c`, `src/ow_hud.c` (`OwInvUiDraw` only), `tests/ow_inv_test.c`
- do not touch: everything else

## Spec
- Cursor value 32 is the equip cell. Down from row 3 goes to it; down from it wraps to row 0 (same column as before is
  not needed: column 0). Up from it goes to row 3 column 0. Left/right on it do nothing.
- `OwInvPick` on the equip cell:
  - nothing held, equip set → the item becomes held (count 1), equip = 0.
  - holding a power-up, equip empty → equip = item, held count - 1.
  - holding a power-up of count 1, equip set → swap.
  - holding anything else → nothing happens.
- Draw: one cell below the grid, left-aligned, with the label `EQUIP`, highlighted when the cursor is on it.

## Acceptance
- [ ] No warnings, `make test` passes with tests for each rule above and the cursor moves.
- [ ] `SMW_OW_GIVE=1` + a scripted pad (add script 10 to `OwScriptPad` in `src/main.c` if needed — one case, like
      scripts 3-7): open the screen, pick the mushroom in slot 8, drop it on the equip cell, close. Log shows equip 16
      and the frame dump after closing shows big Mario. List the PNG path.
- [ ] `SMW_OW_SELFCHECK=1` during that script: only "ok" lines.

## Out of scope
Armor slots, more equip slots, tooltips.

## Review (Claude, 2026-12-19)
Qwen (7a06e9a, 7add0e3, 111bf3d; the runner logged a false fail when the model connection dropped mid-run, the work landed 19 min later). Verdict: **accept.** Cursor 32 and the pick rules match the spec and are tested. My frame of script 10 at tick 470: the EQUIP cell under the grid, highlighted, the mushroom held over it. Phase 3 chain tip: ow/030-equip-slot-ui at d70aaea, ready to merge into feat/open-world after 031 (owner play test).
