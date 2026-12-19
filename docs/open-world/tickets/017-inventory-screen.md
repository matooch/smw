# 017 — Inventory screen (L+R)

Phase: 2 · Depends on: 016 · Branch: ow/017-inventory-screen · Status: todo

## Goal
When a player's inventory is open (015's flag), that player sees all 32 slots and can move stacks between the bag and
the hotbar. The game keeps running.

## Context
- 015 masks the player's game input while the screen is open. The screen's own controls must therefore be read
  inside the simulation from the raw pad (stored in `g_ow`, snapshotted and hashed), because they change the
  inventory.
- Draw it like 016: display-only, from `g_ow`.

## Spec
- 4 rows × 8. The top row is the hotbar.
- D-pad moves a cursor, which is per player and kept in `g_ow`.
- Y picks up or drops a stack, swapping with the target. B closes, and L+R closes too.
- Room for later info: leave a side or bottom strip with the seed and the player's tile coordinates as text.
- Offline with 2+ players: each player's screen occupies a quarter or half of the view. Simplest acceptable: only one
  screen can be open at a time offline; others' L+R is ignored while one is open.

## Files
- create: `src/ow_invui.c/.h` (draw) and pure cursor/swap logic in `src/ow_inv.c` with tests
- edit: `src/ow_edit.c` or `ow_mode.c` (per-frame input when open), `src/main.c` (one draw call)

## Acceptance
- [ ] No warnings, and `make test` passes, including the new cursor/swap tests.
- [ ] A scripted run opens the screen, moves dirt from slot 0 to the bag and back to slot 3, then closes it; the
  slots are printed.
- [ ] A `SMW_SHOT` PNG of the open screen.
- [ ] The §6 determinism run and the self-check pass.
- [ ] Manual (owner): the feel of it.

## Out of scope
The map, crafting and stats.
