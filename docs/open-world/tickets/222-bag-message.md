# 222 — Where your bag is

Part of: 200 · Agent: Sonnet · Branch: ow/222-bag-message · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_hud.c, src/ow_mode.c only if a value is missing. Drawing only.

## Facts
`OwHudLoss(player, coins, before, after)` shows what a death cost. `DrawSatchels` draws bags and, for a death bag off the screen, an icon at the edge. The map is `OwMapDraw`.

## Steps
1. After waking, the loss notice gets a second line: "YOUR BAG IS 120 WEST", or "120 WEST, 40 DOWN" when it is more than 10 rows away. Work it out while drawing from the player's place and their newest
   death bag, so that it counts down while they walk; it disappears after about 10 seconds. On Easy, or when no bag was left, there is no second line.
2. The world map marks the player's own death bags with the bag icon at the right place, over everything but the player's own mark. See how wells or homes are marked.
3. The icon at the screen edge stays as it is, and works in each split-screen pane.

## Accept
- [ ] Pictures: the notice after a death far away, the map with a bag, the edge icon near it.
- [ ] A solo picture without any bag is the same as before (`cmp`).
