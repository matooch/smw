# 039 — Crafting page in the L+R screen

Phase: 5 · Depends on: 038 · Branch: ow/039-craft-screen · Status: todo

## Goal
The L+R screen has two pages, Inventory and Crafting. On Crafting the player scrolls a list of recipes, sees which
they can make, and crafts one with Y.

## Context
- Screen input is in `src/ow_inv.c` (`OwInvInput`, `OwInvCursor`, `OwInvPick`) and the per-player glue
  `OwPlayerInput` (`src/ow_mode.c`); drawing is `OwInvUiDraw` (`src/ow_hud.c`). Tests in `tests/ow_inv_test.c`.
- Today, while the screen is open, a lone L/R release still moves the hotbar selection (check), and L+R closes.
- `src/ow_craft.h` (038). Stations: there are no station blocks in the world yet — pass all stations as available
  (`0xff`) and leave a `shortcut:` comment saying station proximity comes with station blocks.
- All of it is simulation state (the craft changes the inventory): new fields go in `OwInv` (saved and hashed raw).

## Files
- edit: `src/ow_inv.c/.h`, `src/ow_mode.c`, `src/ow_hud.c` (`OwInvUiDraw` only), `tests/ow_inv_test.c`,
  `src/main.c` (only a new `OwScriptPad` case, if you add one)
- do not touch: everything else

## Spec
- `OwInv` gains `page` (0 inventory, 1 crafting) and `rcursor` (recipe index).
- While open: a lone L or R release flips the page (and no longer moves the hotbar selection). L+R still closes.
- Crafting page: Up/Down move `rcursor` (wrapping over `kOwRecipeCount`); Y calls `OwCraft` on that recipe.
  A held stack (`hcount`) is returned before switching pages.
- Draw: 8 visible rows around the cursor; each row shows the output icon + name, and the inputs as icon + count;
  rows you can't craft are dimmed; cursor row highlighted. Title "CRAFTING" / "INVENTORY" at the top.

## Acceptance
- [ ] No warnings, `make test` passes (page flip rules, rcursor wrap, Y crafts when possible and not otherwise).
- [ ] Scripted run: `SMW_OW_GIVE=1` plus a give of 30 stone (extend the GIVE block in `OwBoot` if needed: slot 1 =
      30 stone) and a script that opens the screen, flips to crafting, moves to BENCH, presses Y. Log the inventory:
      one BENCH, stone 22, dirt 95. Frame dump of the crafting page (PNG path in the report).
- [ ] `SMW_OW_SELFCHECK=1` during the script: only "ok" lines.

## Out of scope
Station blocks, crafting several at once, recipe discovery.

## Review (Claude, 2026-12-20)
Qwen (59c0db2, 1302361, 95f7fe4). Verdict: **accept.** `page`/`rcursor` live in `OwInv`, which is already saved and hashed. A lone L/R release flips the page; Up/Down/Y pick and craft.
- Script 12 crafted a bench (stone 30→22, dirt 99→95), and the frame shows 8 rows with unaffordable ones dimmed.
- `shortcut:` every station counts as present until station blocks exist; that is fine for now.
- Nit: the CRAFTING title is drawn over the top edge of the panel.
