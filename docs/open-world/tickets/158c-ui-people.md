# 158c — UI rebuild 3: chests, trade, smith, dialogue

Phase: UI · Depends on: 158b · Branch: ow/158c-ui-people (from 158b) · Status: done, merged as 9a8fd88 · Owner: Codex (Astra)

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
1. Chest and pack side by side with quick-move. Buy and sell as clearly different pages with a receipt: price, purse, number.
2. Smith: the tool now, the tool after, cost and what is missing.
3. Dialogue: name, role, friendship hearts, two lines, choices. Star well list and bed question in the same style.
4. The pause menu and its settings pages in the new style, with the same functions as now.
5. Remove what is left of the old drawing helpers.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the new hit boxes and focus order.
- [ ] Chest, buy, sell, smith, dialogue, star well and pause each done by script with the mouse alone and with a controller alone. Two
      players at one chest and one trader online: nothing lost or doubled.
- [ ] Frames viewed beside their mock-ups at 100% and 50% world zoom, 4:3 and wide, one player and four local players.
- [ ] Self-check 0 mismatches; online with two players in different screens: 0 diverged. Protocol unchanged unless input needs a new field
      (then 58), no world file change. HUD draw time at most 0.5 ms more, in the report.
