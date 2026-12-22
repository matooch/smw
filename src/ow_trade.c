#include "ow_trade.h"
#include "ow_items.h"
#include "ow_craft.h"
#include "ow_rng.h"
#include <stddef.h>

int OwPrice(uint8_t item, bool sell, bool resident) {
  // Registry ids. Zero excludes empty slots, bedrock and unassigned ids.
  static const uint8_t prices[kOwItemIdMax + 1] = {
    [1] = 2, 2, 4, 2, 2, 4, 2, 2, 4,  // surface materials
    [10] = 6, 10, 16, 24, 40,         // ores and gem
    [16] = 12, 32, 24,                // power-ups
    [kOwItemTorch] = 4,
    [24] = 16, 24, 6, 6,              // crafted blocks
    [kMatCoal] = 6, [kOwItemBomb] = 12, [kOwItemHammer] = 50, [kOwItemBoomerang] = 80,
    [32] = 12, 20, 32, 48,            // bars
    [kOwItemCopperSword] = 30, 50, 80, 120,
    [kOwItemCopperShovel] = 30, 50, 80, 120,
    [kOwItemCopperAxe] = 30, 50, 80, 120,
    [kOwItemCopperPick] = 30, 50, 80, 120,
    [kMatStalk] = 4, [kMatCap] = 2,
  };
  int buy = item <= kOwItemIdMax ? prices[item] : 0;
  return sell ? buy / 2 : resident ? buy * 9 / 10 : buy;
}

OwOffers OwTradeOffers(uint64_t seed, uint32_t npc, const OwInv *v) {
  OwOffers o = {0};
  if (npc == kOwCaveTrader) {
    o = (OwOffers){.stock = {kOwItemTorch, kMatCopper, kMatIron, kMatSilver, kMatGold}, .buys = 5};
  } else {
    uint8_t pool[] = {1, 2, 3, 16, 17, 18, 24, 25, 26, 27, 48, 49, 50, 51, kOwItemCopperSword, kOwItemBomb};
    OwRng rng;
    OwRngSeed(&rng, seed ^ ((uint64_t)npc << 32));
    o.buys = 4 + OwRngRange(&rng, 3);
    for (int i = 0; i < o.buys; i++) {
      int j = OwRngRange(&rng, sizeof(pool) - i);
      o.stock[i] = pool[j];
      pool[j] = pool[sizeof(pool) - i - 1];
    }
  }
  for (int i = 0; i < kOwSlots; i++)
    if (v->count[i] && OwPrice(v->item[i], true, false))
      o.slots[o.sells++] = i;
  return o;
}

int OwUpgrades(const OwInv *v, OwUpgrade list[kOwSlots]) {
  int n = 0;
  for (int i = 0; i < kOwSlots; i++) {
    const OwItemDef *item = OwItem(v->item[i]);
    // Each tiered tool family occupies four consecutive ids, copper through gold.
    if (v->count[i] == 1 && item->kind == kKindTool && item->tool_tier && item->tool_tier < 4) {
      int tier = item->tool_tier + 1;
      list[n++] = (OwUpgrade){i, v->item[i] + 1, kOwIronBar + tier - 2, 20 * tier};
    }
  }
  return n;
}

const char *OwUpgradeRefusal(const OwInv *v, uint32_t coins, OwUpgrade u) {
  if (OwInvCount(v, u.bar) < kOwUpgradeBars) return "NEED MORE BARS";
  return coins < u.price ? "NEED MORE COINS" : NULL;
}

void OwTradeInput(OwTalk *talk, uint64_t seed, OwInv *v, uint32_t *coins, int dx, int dy, bool confirm, bool resident) {
  if (talk->line == kOwUpgrade) {
    OwUpgrade list[kOwSlots];
    int n = OwUpgrades(v, list);
    talk->cursor = OwListMove(talk->cursor, dy, n);
    if (confirm && n) {
      OwUpgrade u = list[talk->cursor];
      if (!OwUpgradeRefusal(v, *coins, u)) {
        OwInvRemove(v, u.bar, kOwUpgradeBars);
        *coins -= u.price;
        v->item[u.slot] = u.result;
        talk->cursor = OwListMove(talk->cursor, 0, OwUpgrades(v, list));
      }
    }
    return;
  }
  OwOffers o = OwTradeOffers(seed, talk->npc, v);
  if (dx)
    talk->line = dx > 0 ? kOwSell : kOwBuy;
  bool sell = talk->line == kOwSell;
  int n = sell ? o.sells : o.buys;
  talk->cursor = OwListMove(talk->cursor, dy, n);
  if (!confirm || !n)
    return;
  if (sell) {
    int slot = o.slots[talk->cursor];
    uint32_t price = OwPrice(v->item[slot], true, false);
    if (*coins > UINT32_MAX - price)
      return;
    *coins += price;
    if (!--v->count[slot]) {
      v->item[slot] = 0;
      talk->cursor = OwListMove(talk->cursor, 0, n - 1);
    }
  } else {
    uint8_t item = o.stock[talk->cursor];
    uint32_t price = OwPrice(item, false, resident);
    if (price && *coins >= price && OwInvAdd(v, item))
      *coins -= price;
  }
}
