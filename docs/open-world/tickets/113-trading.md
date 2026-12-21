# 113 — Trading: buy and sell with coins

Phase: villages · Depends on: 109b, 112 · Branch: ow/113-trading (from ow/112-npc-dialogue, merged with
ow/int-1221b for coins) · Status: done · Owner: Codex

## Goal
`VILLAGES.md` §2: confirming "Trade?" on a trader (112's `OwTradeOpen(player, npc)` stub) opens a trade screen. The
player buys items for coins (`g_ow.coins`, 109b) and sells items from their inventory for coins.

## Spec
1. **Setup.** First merge `ow/int-1221b` into this branch so 109b's coins are here. Resolve any conflicts. Coins and
   conversations both live in the player records and zone state.
2. **Stock.**
   - Each trader has a fixed stock list chosen from (seed, NPC id): 4-6 items from the existing item set
     (`src/ow_items.c`): blocks, torches, tools, food if any.
   - Each item has a buy price and a sell price (sell price = about half the buy price). Keep the price table in
     one place.
   - Stock is unlimited for now.
3. **The screen.**
   - Reuse the inventory UI (`src/ow_inv_ui.c`) and its cursor and drawing.
   - Two columns, "Buy" (the trader's stock) and "Sell" (your inventory), with prices and your coin count.
   - A: buy or sell one. B: close.
4. **State.** The open trade, its cursor and every purchase are simulation state: saved, hashed, per player and
   deterministic online. The player is frozen while trading, like in a conversation.
5. **Script.** Add an `SMW_OW_SCRIPT` value that finds a trader, opens the trade, buys one item and sells one.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. Unit-test the price table, buying with too few coins (refused)
      and full inventory (refused).
- [ ] Frames of the trade screen, and of the HUD coins before and after, viewed and listed (never committed).
- [ ] Self-check during a trade: 0 mismatches. Online 8/9 at a village with the same env on both machines: 0
      "diverged" by frame 3,600.

## Done (Codex, 2026-12-21)
Committed by Claude:
- f932fa0: stock, prices and the buy/sell rules, with a test.
- 66f37a5: the trade screen, per-player state (saved, hashed), and script 18.

The setup merge was a no-op: 112 already contained `ow/int-1221b`.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - 32 tests pass.
  - Script 18 buys a gold pick (150 → 30 coins), then sells it (→ 90 coins).
  - Self-check with zones on and off: 0 mismatches.
  - Online 8/9 at a village to frame 7,200: 0 divergences.
- **My check:** I viewed the buy screen: P1 BUY with gold pick 120, stone 4, mushroom 12 and flower 24, plus a SELL
  column and the coin count.
