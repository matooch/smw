# 214 — Split screen: every screen fits in its quarter

Part of: 198 · Agent: Sonnet · Branch: ow/214-panes-fit · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Context
Codex wrote ticket 198 most of the way: `OwPaneDraw` in src/ow_hud.c draws one player's HUD and screens into their pane, `OwPanePointer` maps the mouse. It was cut off
before anybody looked at it.

## Files
src/ow_hud.c, src/ow_pack_layout.h, src/ui_canvas.h, src/main.c. Drawing only: no game state.

## Steps
1. Make pictures with 2, 3 and 4 players apart. `SMW_OW_START=0 SMW_OW_ZONES_WALK=4 ... |--open-world 1234 --simultaneous-coop 4` walks them apart (N players: use N in both). Take them
   at frame 1200.
2. For each player count, open each of these for player 1 and look at the picture: pack, crafting, map, chest, shop, talk. Use SMW_OW_PADPLAY and SMW_OW_CONSOLE; read
   src/ow_input.c (`PadPlay`) for its form. Where a screen can't be opened that way, set it up with an existing SMW_OW_SCRIPT.
3. Write a list: screen, player count, fits or what is cut off, overlaps or lies in another pane.
4. Fix what is wrong. A screen that is too big for a quarter: fewer rows with scrolling as the pack already does in its `compact` form. Never cut text off and never draw
   outside the pane. The HUD of one pane never shows in another.
5. One full screen (solo, and two players together) must look exactly as before: compare the .bmp files of one run before and after with `cmp`.

## Accept
- [ ] The list, before and after, with the picture paths.
- [ ] `cmp` says the solo picture is the same.
- [ ] Unit tests pass, build has no warnings.
