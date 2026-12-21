# 109 — Coins as currency: counter, save, coin blocks

Phase: villages · Depends on: 036 · Branch: ow/109-coins (from ow/int-1221) · Status: todo · Owner: Qwen

## Goal
Each player has a coin count. It is shown on the HUD, saved, and part of the deterministic game state. Coins are
the currency for trading later (113).

## Spec
1. **State.** Add `uint32_t coins[4]` per player to `g_ow` (`src/ow_mode.h`), in `OwSaveLoad` and `OwHash`
   (`src/ow_mode.c`), and in the save file (`src/ow_save.c`; bump the version and keep loading the previous one with
   0 coins).
2. **Earning.** When SMW gives the player a coin in open-world mode (the stock coin counter `player_coins`, or the
   routine that adds a coin; grep `smw_*.c` for the coin-add routine), also add 1 to that player's `coins`.
   - Keep the stock behavior that turns 100 coins into a 1-up out of it: in open-world mode the stock counter may
     keep counting, but `coins` is the real balance.
   - Look for the routine in the stock code and hook it the way other open-world hooks are done (grep `g_ow.active`
     in `smw_0*.c`).
3. **HUD.** Show the count right of the hotbar or under the hearts: a small coin icon and the number. Use the
   existing HUD drawing in `src/ow_hud.c` (the hearts and day icon show how).
4. **Coin blocks.** For now, generation places no blocks (that's 110). Add the debug var `SMW_OW_COINBLOCK=x,y`,
   which puts a stock ?-block with a coin at that window position, so hitting it can be tested.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Add a save round-trip test with coins.
- [ ] Hit the debug coin block: the log or a frame shows coins going from 0 to 1. Frame viewed.
- [ ] Save, quit and reload: the coin count is kept.
- [ ] Self-check walk: 0 mismatches. Online 8/9: 0 "diverged".
