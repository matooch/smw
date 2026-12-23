# 158 — UI pass 2: rebuild today's UI in the new style

Phase: UI · Depends on: 157 (owner approved), 145, 155 · Branch: ow/158-ui-rebuild (from ow/int-1222 then) · Status: split into 158a, 158b and 158c (owner picked A) · Owner: Codex (Astra)

Follow the approved `UI.md`. Don't queue this before the owner has picked a direction.

## Steps
1. A small shared set of drawing and focus helpers, only for parts used at least twice.
2. Move over, one at a time and playable after each: HUD, selector, inventory with armor and accessory slots, crafting with
   stations, chest, trade and smith, dialogue, tags and banners.
3. Mouse, keyboard and controller as designed: hover, click, drag, split, quick-move, wheel, tooltips, prompts.
4. Drawing changes no game state. Anything a click changes goes through the players' synced input, as in ticket 145.
5. Remove the code each new part replaces.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for hit boxes and focus order.
- [ ] Every screen viewed at 100% and 50% zoom, 4:3 and wide, with one player and four, beside its mock-up.
- [ ] Craft, trade, chest and equip each done by script with the mouse alone and with a controller alone.
- [ ] Self-check 0 mismatches; online with both players in menus: 0 diverged. HUD draw time no worse than 0.5 ms more.
