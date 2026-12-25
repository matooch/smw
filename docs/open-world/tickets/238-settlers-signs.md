# 238 — A village that fills up: seeing it

Part of: 204 · Agent: Sonnet · Branch: ow/238-settlers-signs · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_hud.c, src/ow_haunt_game.c or wherever house looks are drawn. Drawing only.

## Steps
1. An empty home that is waiting for somebody has a dark window at night and a small wooden sign "TO LET" at its door (original pixel art; the letters may be plain marks at this size).
2. When somebody moves in: the banner "PIP HAS MOVED IN", with the jingle other good news has. Use the way "town news" are shown (`news`, `news_who` in src/ow_town.c and src/ow_hud.c).
3. The map shows for the first village how many live there: "3 OF 5".

## Accept
- [ ] Pictures: the sign by day and night, the banner, the map.
- [ ] In a world with rules 0 nothing looks different (`cmp`).
