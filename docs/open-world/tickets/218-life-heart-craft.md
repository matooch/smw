# 218 — Craft a life heart, up to seven

Part of: 199 · Agent: Sonnet · Branch: ow/218-life-heart-craft · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

## Files
src/ow_craft.c, src/ow_craft.h, tests/ow_craft_test.c, src/ow_mode.c, src/ow_hud.c

## Steps
1. Recipe at the anvil: 1 life heart from 6 copper bars, 6 iron bars and 10 of a common enemy drop. Look the ids up in src/ow_items.c (32 is a copper bar, 33 iron) and the drops in the
   enemy table (`OwEnemyBySprite`); choose the drop of an enemy that is met on the first two days.
2. It can only be crafted while the player's maximum is below 14 (7 hearts) counting the life hearts they carry: `OwHpMax + 2 * hearts carried < 14`. Find where the game calls `OwCraft` for a
   player (src/ow_mode.c) and refuse there; keep `OwCraft` itself pure.
3. When refused for this reason, the crafting screen shows "ONLY DUNGEONS HOLD MORE" where it shows what is missing. See how ticket 195 shows craft results in src/ow_hud.c.

## Accept
- [ ] Unit test for the recipe. If the limit is a small pure function, test it at 10, 12, 14 and with hearts carried.
- [ ] A run that crafts one at an anvil, and one that is refused at 7 hearts, with pictures of the crafting screen.
- [ ] Self-check run.
