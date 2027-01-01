#include "ow_trade.h"
#include "ow_items.h"
#include "ow_craft.h"
#include "ow_rng.h"
#include <stddef.h>
#include <string.h>

int OwPrice(uint8_t item, bool sell, int off) {
  static const struct { uint16_t buy, sell; } prices[256] = {
    [1] = { 2, 0 },  // GRASS
    [2] = { 2, 0 },  // DIRT
    [3] = { 4, 0 },  // STONE
    [4] = { 2, 0 },  // SAND
    [5] = { 2, 0 },  // GRAVEL
    [6] = { 4, 0 },  // CLAY
    [7] = { 2, 0 },  // MUD
    [8] = { 2, 0 },  // SNOW
    [9] = { 4, 0 },  // ICE
    [10] = { 6, 3 },  // COPPER ORE
    [11] = { 10, 5 },  // IRON ORE
    [12] = { 16, 8 },  // SILVER ORE
    [13] = { 24, 12 },  // GOLD ORE
    [14] = { 80, 40 },  // GEM
    [16] = { 25, 12 },  // MUSHROOM
    [17] = { 420, 60 },  // CAPE
    [18] = { 450, 60 },  // FLOWER
    [19] = { 6, 3 },  // COAL
    [20] = { 4, 2 },  // TORCH
    [23] = { 6, 0 },  // WOOD
    [24] = { 16, 8 },  // BENCH
    [25] = { 24, 12 },  // FURNACE
    [26] = { 5, 2 },  // BRICK
    [27] = { 5, 2 },  // GLASS
    [28] = { 85, 42 },  // HAMMER
    [29] = { 135, 67 },  // BOOMERANG
    [30] = { 16, 8 },  // BOMB
    [31] = { 40, 20 },  // NOVA ORE
    [32] = { 20, 10 },  // COPPER BAR
    [33] = { 34, 17 },  // IRON BAR
    [34] = { 54, 27 },  // SILVER BAR
    [35] = { 80, 40 },  // GOLD BAR
    [36] = { 50, 25 },  // COPPER SWORD
    [37] = { 170, 85 },  // IRON SWORD
    [38] = { 270, 135 },  // SILVER SWORD
    [39] = { 400, 200 },  // GOLD SWORD
    [40] = { 50, 25 },  // COP. SHOVEL
    [41] = { 170, 85 },  // IRON SHOVEL
    [42] = { 270, 135 },  // SIL. SHOVEL
    [43] = { 400, 200 },  // GOLD SHOVEL
    [44] = { 50, 25 },  // COPPER AXE
    [45] = { 170, 85 },  // IRON AXE
    [46] = { 270, 135 },  // SILVER AXE
    [47] = { 400, 200 },  // GOLD AXE
    [48] = { 150, 75 },  // COPPER PICK
    [49] = { 255, 127 },  // IRON PICK
    [50] = { 405, 202 },  // SILVER PICK
    [51] = { 600, 300 },  // GOLD PICK
    [52] = { 2, 0 },  // PLANK
    [53] = { 3, 0 },  // ROOF
    [54] = { 1, 0 },  // WOOD WALL
    [55] = { 14, 7 },  // DOOR
    [56] = { 30, 15 },  // BED
    [57] = { 44, 22 },  // CHEST
    [59] = { 4, 0 },  // STALK
    [60] = { 4, 1 },  // CAP
    [71] = { 130, 65 },  // NOVA BAR
    [72] = { 650, 325 },  // NOVA SWORD
    [73] = { 650, 325 },  // NOVA SHOVEL
    [74] = { 650, 325 },  // NOVA AXE
    [75] = { 975, 487 },  // NOVA PICK
    [76] = { 100, 50 },  // COPPER HELM
    [77] = { 170, 85 },  // IRON HELM
    [78] = { 270, 135 },  // SILVER HELM
    [79] = { 400, 200 },  // GOLD HELM
    [80] = { 650, 325 },  // NOVA HELM
    [81] = { 150, 75 },  // COPPER VEST
    [82] = { 255, 127 },  // IRON VEST
    [83] = { 405, 202 },  // SILVER VEST
    [84] = { 600, 300 },  // GOLD VEST
    [85] = { 975, 487 },  // NOVA VEST
    [86] = { 30, 15 },  // HOE
    [87] = { 50, 25 },  // WATER CAN
    [88] = { 18, 9 },  // SLINGSHOT
    [89] = { 18, 9 },  // FROST BOMB
    [90] = { 2, 1 },  // FIBER
    [91] = { 6, 3 },  // SHELL
    [92] = { 10, 5 },  // WING
    [93] = { 8, 4 },  // BONE
    [94] = { 16, 8 },  // WISP
    [95] = { 20, 10 },  // EMBER
    [96] = { 8, 4 },  // SCALE
    [97] = { 60, 30 },  // PEARL
    [98] = { 4, 2 },  // CLOUD
    [99] = { 6, 0 },  // STONE BRICK
    [100] = { 4, 0 },  // FENCE
    [101] = { 11, 5 },  // LAMP
    [102] = { 10, 5 },  // SIGN
    [103] = { 2, 0 },  // ROPE
    [104] = { 220, 110 },  // ANVIL
    [105] = { 95, 47 },  // COOK POT
    [106] = { 270, 135 },  // CHARM TABLE
    [107] = { 240, 120 },  // TOWN BANNER
    [108] = { 40, 20 },  // TROUGH
    [109] = { 25, 12 },  // NEST
    [110] = { 4, 2 },  // BERRIES
    [111] = { 8, 4 },  // ROOT
    [112] = { 6, 3 },  // GRAIN
    [113] = { 20, 10 },  // GLOWCAP
    [114] = { 11, 5 },  // BREAD
    [115] = { 15, 7 },  // STEW
    [116] = { 35, 17 },  // BERRY PIE
    [117] = { 45, 22 },  // MINER SOUP
    [118] = { 35, 17 },  // SHELL BROTH
    [119] = { 15, 7 },  // SNOW CONE
    [120] = { 17, 8 },  // HATCH FEED
    [121] = { 2, 1 },  // COMPOST
    [122] = { 10, 5 },  // TREE SEED
    [123] = { 30, 15 },  // SPORE
    [126] = { 340, 60 },  // ICE FLOWER
    [127] = { 180, 90 },  // SWIFT SHOES
    [128] = { 100, 50 },  // LANTERN
    [129] = { 360, 180 },  // MINER CHARM
    [130] = { 60, 30 },  // REED MASK
    [131] = { 330, 165 },  // FROST CHARM
    [141] = { 180, 90 },  // SPOTTED EGG: a day of copper. Never stocked.
    [kOwItemWoodPick] = { 6, 0 },
    [kOwItemBlueprint] = { 10, 0 },
    [kOwItemPipe] = { 150, 50 },
    [kOwItemStoneWall] = { 1, 0 },
    [145] = { 3, 1 },  // BRICK WALL
    [146] = { 3, 0 },  // S.BRICK WALL
    [147] = { 1, 0 },  // SAND WALL
    [kOwItemWindow] = { 3, 1 },
  };
  int buy = prices[item].buy;
  return sell ? prices[item].sell : (buy * (100 - off) + 50) / 100;
}

static int KeyCount(uint8_t keys) {
  int count = 0;
  for (; keys; keys >>= 1) count += keys & 1;
  return count;
}

static int PurseIndex(OwMarket m, uint32_t npc) {
  const OwDialogue *d = m.state;
  if (d->day != m.day) return 0;
  for (unsigned i = 0; i < d->used; i++)
    if (d->purse[i].npc == npc && d->purse[i].left == m.left) return i;
  return d->used;
}

int OwPurseLeft(OwMarket m, uint32_t npc) {
  int i = PurseIndex(m, npc);
  if (i == kOwTalkSites) return 0;
  int budget = 100 + 40 * KeyCount(m.keys);
  return budget - (m.state->day == m.day ? m.state->purse[i].spent[m.player] : 0);
}

int OwTrustDiscount(int trust, int off) {
  off += trust >= 4 ? 10 : trust == 3 ? 5 : 0;
  return off > 25 ? 25 : off;
}

OwOffers OwTradeOffers(uint64_t seed, uint32_t npc, const OwInv *v, uint8_t keys, int trust) {
  OwOffers o = {0};
  if (npc == kOwCaveTrader) {
    o = (OwOffers){.stock = {kOwItemTorch, kMatCopper, kMatIron, kMatSilver, kMatGold}, .buys = 5};
  } else {
    int tier = KeyCount(keys) / 2 + (trust >= 4 ? 2 : trust == 3);
    if (tier > 3) tier = 3;  // Gold is the last that is sold.
    uint8_t pool[] = {1, 2, 3, 16, 24, 25, 26, 27, 48 + tier, 36 + tier, 40 + tier,
                      44 + tier, 76 + tier, 81 + tier, kOwItemBomb, 90, 59, 60, 111, 17, 18};
    int available = sizeof(pool) - (tier < 2 ? 2 : 0);
    OwRng rng;
    OwRngSeed(&rng, seed ^ ((uint64_t)npc << 32));
    o.buys = 4 + OwRngRange(&rng, 3);
    for (int i = 0; i < o.buys; i++) {
      int j = OwRngRange(&rng, available - i);
      o.stock[i] = pool[j];
      pool[j] = pool[available - i - 1];
    }
    if (trust == 1) o.buys = 3;  // The basics: the first of their stock.
  }
  for (int i = 0; i < kOwSlots; i++)
    if (v->count[i] && OwPrice(v->item[i], true, 0))
      o.slots[o.sells++] = i;
  return o;
}

int OwUpgrades(const OwInv *v, OwUpgrade list[kOwSlots]) {
  static const uint8_t next[256] = {
    [36] = 37, 38, 39, 72, [40] = 41, 42, 43, 73,
    [44] = 45, 46, 47, 74, [48] = 49, 50, 51, 75,
  };
  static const uint8_t bars[] = {0, 32, 33, 34, 35, 71};
  int n = 0;
  for (int i = 0; i < kOwSlots; i++) {
    int result = next[v->item[i]];
    if (result && v->count[i] == 1) {
      int tier = OwItem(result)->tool_tier;
      list[n++] = (OwUpgrade){i, result, bars[tier], 20 * tier};
    }
  }
  return n;
}

const char *OwUpgradeRefusal(const OwInv *v, uint32_t coins, OwUpgrade u, int trust) {
  // Trust 1 works copper tools (into iron), 2 iron, 3 silver, 4 gold into nova.
  if (trust && OwItem(u.result)->tool_tier > trust + 1) return "EARN MORE TRUST";
  if (OwInvCount(v, u.bar) < kOwUpgradeBars) return "NEED MORE BARS";
  return coins < u.price ? "NEED MORE COINS" : NULL;
}

void OwTradeInput(OwTalk *talk, uint64_t seed, OwInv *v, uint32_t *coins, int dx, int dy, bool confirm, int off, OwMarket market) {
  if (talk->line == kOwUpgrade) {
    OwUpgrade list[kOwSlots];
    int n = OwUpgrades(v, list);
    talk->cursor = OwListMove(talk->cursor, dy, n);
    if (confirm && n) {
      OwUpgrade u = list[talk->cursor];
      if (!OwUpgradeRefusal(v, *coins, u, market.trust)) {
        OwInvRemove(v, u.bar, kOwUpgradeBars);
        *coins -= u.price;
        v->item[u.slot] = u.result;
        v->hand = 0;
        talk->cursor = OwListMove(talk->cursor, 0, OwUpgrades(v, list));
      }
    }
    return;
  }
  OwOffers o = OwTradeOffers(seed, talk->npc, v, market.keys, market.trust);
  if (dx)
    talk->line = dx > 0 ? kOwSell : kOwBuy;
  bool sell = talk->line == kOwSell;
  int n = sell ? o.sells : o.buys;
  talk->cursor = OwListMove(talk->cursor, dy, n);
  if (!confirm || !n)
    return;
  if (sell) {
    int slot = o.slots[talk->cursor];
    uint32_t price = OwPrice(v->item[slot], true, 0);
    if (*coins > UINT32_MAX - price || (int)price > OwPurseLeft(market, talk->npc))
      return;
    OwDialogue *d = market.state;
    if (d->day != market.day) {
      d->day = market.day;
      d->used = 0;
      memset(d->purse, 0, sizeof(d->purse));
    }
    int i = PurseIndex(market, talk->npc);
    if (i == d->used)
      d->purse[d->used++] = (struct OwPurse){.npc = talk->npc, .left = market.left};
    d->purse[i].spent[market.player] += price;
    *coins += price;
    v->hand = 0;
    if (!--v->count[slot]) {
      v->item[slot] = 0;
      talk->cursor = OwListMove(talk->cursor, 0, n - 1);
    }
  } else {
    uint8_t item = o.stock[talk->cursor];
    uint32_t price = OwPrice(item, false, OwTrustDiscount(market.trust, off));
    if (price && *coins >= price && OwInvAdd(v, item)) {
      *coins -= price;
      v->hand = 0;
    }
  }
}
