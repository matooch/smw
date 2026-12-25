# 234 — Quests: trust opens better goods

Part of: 203 · Agent: Sonnet · Branch: ow/234-quest-trade · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Fulfilling more elaborate quests, like defeating a ghost house or a castle, unlocks more trading or upgrades."

## Files
src/ow_trade.c, src/ow_trade.h, tests/ow_trade_test.c, src/ow_folk_game.c, src/ow_mode.c, src/ow_hud.c

| Trust | Trader | Smith | Innkeeper |
|---|---|---|---|
| 1 | 3 basic goods | copper upgrades | bed |
| 2 | the full stock of now | iron upgrades | bed, and a meal once a day |
| 3 | also the goods of one tier higher, 5% off | silver upgrades | |
| 4 | the best goods, 10% off | gold and nova upgrades | |

## Steps
1. `OwTradeOffers` gets the trust as a parameter. Trust 1 shows the first 3 of its stock; from 3 the `tier` it works out from the keys is one higher, from 4 two higher, never above the last. Stock must stay the same for the same
   seed, villager, keys and trust. In worlds with rules 0 use trust 2, which is what there is now.
2. `OwUpgradeRefusal` refuses an upgrade above the trust with "EARN MORE TRUST". The upgrade is shown, so the player knows what is to come.
3. Discounts add to `OwLevelDiscount`, at most 25% together.
4. The cave trader (`kOwCaveTrader`) is not part of this.

## Accept
- [ ] Unit tests for each trust and for rules 0 (same offers as before).
- [ ] Pictures of the shop with trust 1, 2 and 4. Self-check with a purchase.
