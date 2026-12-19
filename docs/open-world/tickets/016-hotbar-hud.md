# 016 — Hotbar HUD at the bottom of the screen

Phase: 2 · Depends on: 015 · Branch: ow/016-hotbar-hud · Status: todo

## Goal
In open-world mode, the SMW item reserve box at the top is gone. The bottom of the screen shows each local player's
8 hotbar slots with the item, count and selection.

## Context
- The port draws its own overlays into `pixel_buffer` after the PPU renders (main.c ~400, `GameMenuDraw*` in
  `src/game_menu.c`). Draw the HUD the same way: it is display-only and never touches `g_ram` or `g_ow`.
- Item icons: sample a 16×16 tile from the current frame? No: draw simple original icons (colored square plus edge
  for grass, dirt and stone) at 12×12. Numbers come from the menu's existing font code.
- Which players: offline, every player in the game. Online, only this machine's player (coop.h tells which).
- The reserve box is drawn by SMW's status bar code (layer 3 tiles). Find where it is drawn and skip only the box in
  open-world mode. Simplest acceptable: skip the reserve item and box tiles. Don't change gameplay RAM: skipping must
  be draw-side only, or a flag that is the same on every machine.

## Files
- create: `src/ow_hud.c/.h`
- edit: `src/main.c` (one call next to the other overlay draws), the status bar spot (≤ 10 lines)

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] A `SMW_SHOT` PNG with `SMW_OW_GIVE=1` shows the hotbar at the bottom: dirt ×99 in a highlighted slot 0, and no
  item box at the top. A second PNG, after a scripted R press, shows the highlight on slot 1.
- [ ] Two local players: two hotbars that don't overlap.
- [ ] The §6 determinism run passes, since nothing in the simulation changed.

## Out of scope
The inventory screen (017).
