# 158b — UI rebuild 2: pack, crafting and map tabs

Phase: UI · Depends on: 158a · Branch: ow/158b-ui-pack (from 158a) · Status: done, merged as 9a8fd88 · Owner: Codex (Astra)

Design: [UI.md](../UI.md). **The owner picked direction A on 2026-12-23**: the horizontal belt with the spatial pack, and B's category list only
for browsing recipes. Mock-ups: `/private/tmp/ow157-ui-design-pass/v3/*.png` (local; never commit). Where they differ, these win:
- Y runs, X opens the pack, Start/Esc opens and closes the pause menu. Pack, Craft and Map are tabs of one screen.
- Colors, plates, type and spacing come from UI.md. Fit the layout to the game's own picture (256 wide at 4:3, wider on wide screens,
  224 high): keep the proportions, don't copy 320 x 180 coordinates. Item pictures are the game's own 16 px icons, never the
  mock-up's stand-ins.
- Drawing changes no game state. What a click changes goes through the synced input (ticket 145).
- Remove the old code each new part replaces. One set of shared helpers, only for parts used at least twice.
- Armor isn't decided: show the slots that exist (power, two accessories), with room for helm and vest.

## Steps
1. Pack: the 8 x 4 grid, whose top row is the belt; gear beside it; details of the focused item; the goal.
2. Craft: B's list. Stations as categories, recipes as rows, needed items with what is missing. Every recipe is visible; only those that can be
   made here and now can be confirmed.
3. Map: ticket 172's page in the new style, as the third tab.
4. Mouse: hover, click, drag, split, quick-move, wheel. Controller and keyboard: everything the mouse can do. The table "Press counts" in UI.md is
   the goal.
5. The screen closes by itself when its player is hit, as UI.md says, and items being carried go back to where they were.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the new hit boxes and focus order.
- [ ] Move, split, quick-move, equip, craft and pin each done by script with the mouse alone and with a controller alone. No item is
      ever lost or doubled, also when the screen closes in the middle of a drag, on death, and online.
- [ ] Frames viewed beside their mock-ups at 100% and 50% world zoom, 4:3 and wide, one player and four local players.
- [ ] Self-check 0 mismatches; online with two players in different screens: 0 diverged. Protocol unchanged unless input needs a new field
      (then 58), no world file change. HUD draw time at most 0.5 ms more, in the report.
