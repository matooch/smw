# 037 — Mining takes time: hardness and picks

Phase: 5 · Depends on: 036 · Branch: ow/037-dig-hardness · Status: todo

## Goal
Holding X on a block mines it over `hardness` frames instead of instantly. A pick in the selected hotbar slot mines
faster, and ores need a pick of their tier. A small progress bar shows the mining.

## Context
- Digging: `OwPlayerEdit` in `src/ow_edit.c` (dig on X with `dig_cooldown`). The aimed tile comes from `src/ow_aim.c`.
- `OwItem(id)` (036): `hardness`, `tool_tier`, `kind`. Selected item: `OwInvSelectedItem(&g_ow.inv[p])`.
- New per-player state goes in `g_ow` (`src/ow_mode.h`) **and** in `OwSaveLoad` + `OwHash` (`src/ow_mode.c`).
- HUD: `src/ow_hud.c` draws the hearts and hotbar per local player.

## Files
- edit: `src/ow_edit.c`, `src/ow_mode.h/.c`, `src/ow_hud.c`, `src/ow_items.c/.h` (one pure helper),
  `tests/ow_items_test.c`
- do not touch: everything else

## Spec
- Pure helper `int OwDigFrames(uint8_t block, uint8_t selected_item)`: -1 if it cannot be dug (hardness 0, or the
  block's tool_tier > the pick's tier; bare hands = tier 0), else `hardness` divided by (1 + pick tier), at least 2.
- State per player: `dig_x`, `dig_y` (world column / row being mined, uint16 / uint8), `dig_left` (frames left, uint8).
- While X is held in dig mode on the same tile, `dig_left` counts down; at 0 the tile is dug as today (item added).
  Aim moves to another tile or X released → progress resets. A tile that cannot be dug does nothing.
- Placing is unchanged. Remove `dig_cooldown` only if it becomes unused (keep it if place uses it).
- HUD: while `dig_left` > 0, a 24 x 3 px bar above the hearts fills from 0 to full.

## Acceptance
- [ ] No warnings, `make test` passes, including `OwDigFrames` cases (dirt bare 8; stone with copper pick 10; iron ore
      bare -1; iron ore with copper pick 20; bedrock -1).
- [ ] `SMW_OW_SCRIPT=1` (the dig walk) still digs: with `SMW_OW_LOG` it prints the same number of digs as before,
      later in time. Report both counts and frames.
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_SCRIPT=1`: only "ok" lines. Online two-instance run with script 1/2 for 60 s: no
      "diverged".
- [ ] `SMW_SHOT` frame while mining stone shows the bar (PNG path in the report).

## Out of scope
Crack graphics on the tile, tool durability.
