# 220 — What a death costs, by difficulty

Part of: 200 · Agent: Sonnet · Branch: ow/220-death-loss · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "When you die, your inventory gets left behind where you died. Lesser difficulty can disable loose inventory, but baseline you should."

## Files
src/ow_satchel.h, src/ow_satchel.c, tests/ow_satchel_test.c, src/ow_mode.c

| Difficulty | Left behind | Coins lost | Bag stays |
|---|---|---|---|
| Easy | Nothing | A tenth | - |
| Normal | Pack, belt, and what the cursor holds | A quarter | 2 days |
| Hard | Also what is worn: `equip`, helm, vest, both accessories | Half | 1 day |

## Steps
1. `OwDeathLoss` follows this table instead of the number of keys. Drop its `keys` parameter, and in the caller `OwRespawn` (src/ow_mode.c). Items of kind kKindKey stay with the player.
2. Hard needs 5 more places in a bag, `kSatchelSlots`. That array is saved: look how src/ow_save.c writes a bag (33 ids and counts). Raise the save version and read older bags with 33.
   Follow the recipe in QWEN.md.
3. `OwExpire(s, now, days)`: 2 days, on Hard 1. Drops thrown by hand (`death == 0`) keep 1 day. Fix the caller.
4. `NewBag` when all 32 are used: remove the oldest dropped one (`death == 0`); if all are from deaths, the oldest whose owner has a newer one; never the newest bag of any player.
5. The bag's picture for a death (`b->death`) stays.

## Accept
- [ ] Unit tests: each row of the table, keys stay, both lifetimes, a full table, picking up gives everything back, the old save form.
- [ ] Runs with `SMW_OW_DIFFICULTY=easy`, normal and `hard`: give items, die (SMW_OW_HURT_EVERY), log "ow death ... lost". Walk back over the bag: things are back.
- [ ] Self-check run with deaths, solo and two players.
