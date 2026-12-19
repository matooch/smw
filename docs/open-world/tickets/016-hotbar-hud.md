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

## Review (Claude, 2026-12-19)
A Sonnet subagent did this on `ow/016-hotbar-hud` (aa5c3ea, a8cf231), on top of 015. Verdict: **accept, pending
the owner's look.**
- `src/ow_hud.c` is draw-only, from `g_ow.inv`. It sits in `main.c` with the other overlays.
- Online it draws only the local player's bar (`CoopLocalPlayer()`). Offline it draws every player's bar.
- The SMW item box, the item sprite and the co-op per-player reserve squares are hidden, gated on `g_ow.active`.
  The reserve item still works in gameplay.
- I looked at the PNGs: one bar at the bottom with dirt ×99 and the highlight moving after R, and two
  non-overlapping bars in 2P with no reserve squares at the top.
- `make test` is ok ×6, there are no warnings, and line endings are kept. The self-check is clean, and the
  two-instance run has no divergence.
- Not checked: the online bar render, 3–4P, and widescreen widths.
