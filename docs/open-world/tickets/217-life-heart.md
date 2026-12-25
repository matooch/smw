# 217 — The life heart: one heart more, for good

Part of: 199 · Agent: Sonnet · Branch: ow/217-life-heart · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Gain it either by crafting a special advancement, or finding resources in dungeons."

## Files
src/ow_items.h, src/ow_items.c, tests/ow_items_test.c, src/ow_hp.*, src/ow_edit.c, src/ow_trade.c, src/ow_hud.c, src/coop.c

## Steps
1. New item 151 `kOwItemLifeHeart`, name "LIFE HEART", kind kKindMaterial, stack 9. `kOwItemIdMax` becomes 151. Search for arrays sized by, and loops up to, `kOwItemIdMax`, and for
   everything that lists item 150 (`kOwItemBlueprint`), so that nothing is forgotten: names, prices, icons.
2. An icon: original pixel art, a red heart with a gold rim and a white glint, 16 x 16, in the same form as the neighbours' icons. Find out how item 150 or 142 gets its picture and do the same.
3. Pure: `bool OwHpGrow(OwHp *h)`: when `OwHpMax(h) < kOwMaxHp`, adds 2 to max, fills hp, returns true; else false. Test it from 10 up to 20 and once more.
4. Use: `FarmAction` in src/ow_edit.c is where the place button eats food. Before `OwEat`: with a life heart in hand, if `OwHpGrow(&g_ow.hp[slot])` then `OwInvTakeSelected`, `io_sound_ch4 = 5`
   (check in the code which sound a 1-up has and use that one), log line "ow heart p%d max %d". At 10 hearts nothing is spent.
   The first `if (...) return;` in that function lets only some items through: add this one.
5. Traders don't sell it and don't buy it (price 0).

## Accept
- [ ] Unit tests. A run with `give 151 2` (see src/ow_console.c for how `give` takes names or numbers), using both: log lines "max 12", "max 14", and a picture of 7 hearts.
- [ ] Self-check run while using one.
