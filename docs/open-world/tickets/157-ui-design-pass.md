# 157 — UI pass 1: audit, one visual style, mock-ups of every screen

Phase: UI · Depends on: 146 · Branch: ow/157-ui-design-pass (from ow/int-1222) · Status: done; owner picks a direction · Owner: Codex (Astra)

Design only: no game code changes. The owner looks at the mock-ups before pass 2 (158) starts.

Read: [CONTROLS.md](../CONTROLS.md) (PC only: mouse and keyboard, or controller), [ART.md](../ART.md) and `assets/art/STYLE.md`
(their copying rules apply), [BALANCE.md](../BALANCE.md) sections 3, 4 and 8, [SCRIPT.md](../SCRIPT.md) sections 0 and 2,
[BOSSES.md](../BOSSES.md) section 1, [RELATIONSHIPS.md](../RELATIONSHIPS.md), [FARMING.md](../FARMING.md), [STORY.md](../STORY.md)
section 4b, [REMAINING.md](../REMAINING.md). Today's UI is in `src/ow_hud.c`, `src/game_menu.c` and `src/smw_player_setup.c`.

## What to cover
**Exists now:** hotbar, hearts, coins, day icon and counter; block selector; inventory; crafting page; chest; trade and smith;
dialogue box; villager name tags; village banner; held tools; the game menu; player setup. Both one player and several on one
machine, where the HUD is drawn once per player.

**Planned:**
- *Play:* armor, helm, vest and 2 accessory slots; breath; food and buff timers; boss HP bar with name; raid banner, raid HUD and
  captain; goal line with edge arrow; key banner and the seven keys; death and satchel marker; stronghold countdown.
- *Screens:* crafting with 83 recipes and 5 stations; trade with purse, stock and relationship discount; villager page (name,
  trait, hearts, gifts, jobs, daily request); town and banner page; blueprints; farming and Yoshi info; map with star wells
  and marks; character looks.
- *Outside play:* start screen (continue, new world with name, seed and difficulty, delete with confirmation, host, join,
  settings, quit); pause; settings; rebinding for both devices; waiting for players and lost connection.

## Steps
1. **Audit.** Capture every screen that exists at 100% and 50% zoom, 4:3 and wide, one player and four. List each problem with its
   picture: overlap, small text, cut-off names, weak contrast over snow, sky and lava, unclear selection, too many presses.
2. **One style.** Panels, slots, buttons, tabs, lists, tooltips, bars, text sizes, colors, focus and disabled states, spacing,
   sounds by name, and short motion. Warm, readable pixel art of its own that fits the world; not a copy of any game's UI.
3. **Rules for input.** Everything works fully with the mouse alone, keyboard alone and controller alone. Prompts follow the
   last device used. Hover and focus look the same. Drag, split and quick-move of stacks. Give the presses each common task takes,
   now and after.
4. **Rules for co-op.** Online, the world never stops for a menu. On one machine, menus stay in that player's part of the
   screen. Nothing hides a player who is in danger.
5. **Readability.** Text size option, never color alone, contrast of at least 4.5:1 for text, damage flash can be reduced, and it
   works at 1280x720 and on a TV.
6. **Mock-ups** of every item above, at real pixel size with real item names and lengths, drawn by a throwaway program from
   original pixels. Group them on contact sheets. For the HUD and the inventory, show **two different directions**.
7. **Look hard, then redo.** Critique your own sheets and improve them at least twice. Keep the versions.
8. **`UI.md`:** the audit, the style with exact sizes and colors, each screen's layout and input, which data it needs, what needs
   a feature first, and the order to build. Keep it under 500 lines.

## Deliver
Everything goes in `/private/tmp/ow157-ui-design-pass/`: `UI.md`, the sheets as PNG, and the program. Leave the worktree
unchanged; pictures with game frames are ROM-derived and must never be committed.

## Acceptance
- [ ] Every item in both lists has a mock-up or a stated reason why not.
- [ ] No text overflows with the longest real names, prices and counts.
- [ ] Two directions for HUD and inventory, with your pick and why.
- [ ] A list of decisions the owner should make, at most five.
