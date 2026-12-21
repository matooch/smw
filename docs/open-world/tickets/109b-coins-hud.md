# 109b — Coins: HUD count and debug coin block

Phase: villages · Depends on: 109 · Branch: ow/109b-coins-hud (from ow/109-coins) · Status: todo · Owner: Qwen

The rest of ticket 109 (read it). `g_ow.coins[p]` already exists and is saved and hashed.

## Steps
1. **HUD.** Show a small coin icon and the number for the local player, left of the hotbar or under the hearts.
   Use the existing HUD drawing in `src/ow_hud.c`: the hearts and the day icon show how to draw small original icons
   and digits. Never use ROM art.
2. **Debug coin block.** `SMW_OW_COINBLOCK=x,y` puts a stock ?-block that holds a coin at that window position
   (Map16 for the question block; find it in `src/ow_items.c` or the stock tables). Hitting it gives coins through
   the stock routine, which the 109 hook counts.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame shows the coin count on the HUD. Hit the debug block (script or walk): the count goes up, shown in a
      frame or the log.
- [ ] Self-check walk: 0 mismatches.
