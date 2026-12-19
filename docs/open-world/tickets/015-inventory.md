# 015 — Per-player inventory: dig collects, place spends

Phase: 2 · Depends on: 014 · Branch: ow/015-inventory · Status: todo

## Goal
- Each player has 32 slots: 8 hotbar slots plus 24 bag slots.
- Digging a tile adds one block of that type, and placing uses the selected hotbar slot.
- L or R alone moves the selection, and L+R together toggles the inventory-open flag.

## Context
- `OwState g_ow` (`src/ow_mode.h`) is snapshotted (`OwSaveLoad`, field by field) and hashed (`OwHash`). New fields
  go there, with both functions updated.
- There is already a `selected[4]` field. Dig and place live in `OwPlayerEdit` (`src/ow_edit.c`).
- L/R come from the loaded player's controller bytes (`io_controller_hold2` / `press2`; find the L and R bits in
  `PollJoypadInputs`). Read them through the per-player context, like `OwXPressed`.
- Today R and L also scroll the screen in levels (SMW's L/R camera shift). In open-world mode L/R must do only
  inventory things: find where SMW reads them for the scroll and skip that when `g_ow.active`.
- Chord: L+R pressed within 4 frames of each other counts as "both", and opens or closes the inventory. A lone L or R
  moves the selection on release, so the chord never also moves it. Keep the rule in pure code and unit-test it.

## Files
- create: `src/ow_inv.c/.h` (pure: add, remove, select, chord; no game headers), `tests/ow_inv_test.c`
- edit: `src/ow_mode.h/.c` (state, save/load, hash), `src/ow_edit.c`, the L/R scroll spot (≤ 5 lines)

## Spec
- Slot = {item id (the OwTile id; 0 = empty), count 1–99}.
- Adding fills a matching stack in the hotbar, then in the bag; otherwise the first empty slot in the hotbar, then
  in the bag. If everything is full, the block is lost (digging still works).
- Placing uses the selected slot's item. With an empty selected slot, nothing is placed.
- A new world starts with empty slots. Debug env `SMW_OW_GIVE=1` starts each player with 99 dirt in slot 0, for
  testing.
- While the inventory is open, the player's game input is masked to nothing (the screen comes in 017). The mask must
  be inside the simulation (it reads g_ow), so it rolls back.

## Acceptance
- [ ] No warnings, and `make test` passes, including the new test (stacking, overflow, chord timing).
- [ ] A scripted run digs 3 blocks, places 2 and leaves 1 in slot 0; print the slots at the end.
- [ ] Only L or R moves the selection, and L+R toggles open. The screen no longer shifts on L/R in open-world mode.
- [ ] The §6 determinism run and `SMW_OW_SELFCHECK` both pass.

## Out of scope
Drawing (016 and 017) and item drops as sprites.

## Review (Claude, 2026-12-19)
A Sonnet subagent did this on `ow/015-inventory` (8fee19a, bfd7848), on top of 014. Verdict: **accept.**
- Pure rules and tests are in `src/ow_inv.c` (stacking, overflow, chord timing). `g_ow.inv[4]` replaces `selected`,
  and is saved and hashed.
- Dig adds the dug type to the inventory. Placing spends from the selected slot, and only after a successful write.
- L/R are read per player, then cleared from the pad bytes, so SMW's L/R scroll and the L+A debug counter never see
  them. The scroll is also gated.
- While the inventory is open, that player's input is masked inside the simulation.
- The scripted pad moved to `OwScriptPad()`, so it works offline too. Scripts 3–5 are new.
- `make test` is ok ×6, there are no warnings, and line endings are kept. The self-check is clean, and both
  two-instance runs (with and without L/R chords) have no divergence.
- Not checked: the extra-player L/R path, and `SMW_OW_GIVE`. Both machines must set `SMW_OW_GIVE` online.
