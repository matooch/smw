# 198 — Split screen: HUD, screens and starting it

Phase: local co-op · Depends on: 197 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

## Do
1. **HUD per pane.** Hearts, belt with the held item, coins, day, selector, badges, name tags, banners, boss bar and messages of a player are
   drawn in and clipped to their pane, readable at a quarter of the screen. `OwHudDraw` already has a `compact` form for local co-op.
2. **Screens per pane.** Pack, crafting, chest, shop, talk, map, well, job, blueprint and bed question open in their player's pane; the
   others play on. If a full layout can't fit a quarter pane, scale it by a whole factor or show fewer rows; never cut text off.
3. **Mouse.** Player 1 may use mouse and keyboard: pointer, hover and clicks map to player 1's pane (OwCanvasToScreen, OwHudCell,
   src/ow_input.c). A click in another pane does nothing.
4. **Starting it.** The start screen (src/start_screen.c) gets PLAYERS 1-4 for a new and an existing world, with a line of which controller each
   player has. With one controller too few, player 1 has mouse and keyboard. Refuse to start with too few devices and say so. A controller
   that is unplugged shows its player's pane as waiting, not the whole game. `--open-world SEED --simultaneous-coop N` keeps working.
5. Player 2-4 in an existing world start beside player 1 the first time and at their own saved place afterwards.
6. README: how to start it and the layouts.

## Accept
- Pictures at 2, 3 and 4 players apart: HUD, one pack open with others playing, a shop and a talk at once, the map.
- Pad play for the start screen's player count. A world saved with 3 players loads with 1, 2 and 4.
- Unit test for the pointer to pane mapping. Self-check 0 mismatches.
