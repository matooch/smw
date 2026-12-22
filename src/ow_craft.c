// Open-world recipes and pure crafting (ticket 038). Pure; see ow_craft.h.
#include "ow_craft.h"
#include "ow_items.h"
#include "ow_gen2.h"

// Item ids from the registry (src/ow_items.c); named here so the table reads clearly.
enum { kItemDirt = 2, kItemStone = 3, kItemSand = 4, kItemClay = 6, kItemMud = 7,
       kItemCopperOre = 10, kItemIronOre = 11, kItemSilverOre = 12, kItemGoldOre = 13,
       kItemGem = 14, kItemBench = 24, kItemFurnace = 25, kItemBrick = 26, kItemGlass = 27,
       kItemCopperBar = 32, kItemIronBar = 33, kItemSilverBar = 34, kItemGoldBar = 35 };

static const uint8_t kStationBlocks[] = {
  [kStationBench] = kMatBench, [kStationFurnace] = kMatFurnace,
};

const char *OwStationName(uint8_t station) {
  return OwItem(kStationBlocks[station])->name;
}

uint8_t OwStationsNear(int x, int y, uint8_t (*tile)(int, int)) {
  enum { radius = 6 };
  uint8_t mask = 0;
  for (int dy = -radius; dy <= radius; dy++)
    for (int dx = -radius; dx <= radius; dx++) {
      if (dx * dx + dy * dy > radius * radius) continue;
      uint8_t id = tile(x + dx, y + dy);
      if (id == kMatVillageBench) id = kMatBench;
      for (unsigned i = 1; i < sizeof(kStationBlocks); i++)
        if (id == kStationBlocks[i]) mask |= 1u << i;
    }
  return mask;
}

// The recipe table. Order: stations, bars and materials, tools, power-ups.
const OwRecipe kOwRecipes[] = {
  // Station blocks: the bench needs no station, the furnace a bench.
  { kItemBench,   1, kStationNone,    { kItemStone, kItemDirt, 0 }, { 8, 4, 0 } },
  { kItemFurnace, 1, kStationBench,   { kItemStone, 0, 0 },         { 20, 0, 0 } },
  // Bars: 3 of the ore in the furnace.
  { kItemCopperBar, 1, kStationFurnace, { kItemCopperOre, 0, 0 }, { 3, 0, 0 } },
  { kItemIronBar,   1, kStationFurnace, { kItemIronOre,   0, 0 }, { 3, 0, 0 } },
  { kItemSilverBar, 1, kStationFurnace, { kItemSilverOre, 0, 0 }, { 3, 0, 0 } },
  { kItemGoldBar,   1, kStationFurnace, { kItemGoldOre,   0, 0 }, { 3, 0, 0 } },
  // Building materials in the furnace.
  { kItemBrick, 2, kStationFurnace, { kItemClay, 0, 0 }, { 2, 0, 0 } },
  { kItemGlass, 1, kStationFurnace, { kItemSand, 0, 0 }, { 2, 0, 0 } },
  // Picks at the bench; each tier consumes the previous one.
  { kOwItemCopperPick, 1, kStationBench, { kItemCopperBar, 0, 0 },         { 6, 0, 0 } },
  { 49,                1, kStationBench, { kItemIronBar, kOwItemCopperPick }, { 6, 1, 0 } },
  { 50,                1, kStationBench, { kItemSilverBar, 49 },           { 6, 1, 0 } },
  { kOwItemGoldPick,   1, kStationBench, { kItemGoldBar, 50 },             { 6, 1, 0 } },
  { kOwItemCopperShovel + 0, 1, kStationBench, { kItemCopperBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperAxe + 0, 1, kStationBench, { kItemCopperBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperShovel + 1, 1, kStationBench, { kItemIronBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperAxe + 1, 1, kStationBench, { kItemIronBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperShovel + 2, 1, kStationBench, { kItemSilverBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperAxe + 2, 1, kStationBench, { kItemSilverBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperShovel + 3, 1, kStationBench, { kItemGoldBar, kItemStone }, { 2, 1 } },
  { kOwItemCopperAxe + 3, 1, kStationBench, { kItemGoldBar, kItemStone }, { 2, 1 } },
  { kOwItemBomb, 3, kStationBench, { kMatCoal, kItemIronBar }, { 1, 1 } },
  { kOwItemHammer, 1, kStationBench, { kItemIronBar }, { 2 } },
  { kOwItemBoomerang, 1, kStationBench, { kItemSilverBar }, { 2 } },
  { kOwItemCopperSword + 0, 1, kStationBench, { kItemCopperBar }, { 2 } },
  { kOwItemCopperSword + 1, 1, kStationBench, { kItemIronBar }, { 2 } },
  { kOwItemCopperSword + 2, 1, kStationBench, { kItemSilverBar }, { 2 } },
  { kOwItemCopperSword + 3, 1, kStationBench, { kItemGoldBar }, { 2 } },
  // Power-ups at the bench.
  { kOwItemMushroom, 1, kStationBench, { kItemCopperBar, kItemMud }, { 2, 1, 0 } },
  { kOwItemFlower,   1, kStationBench, { kItemGoldBar, kOwItemGem }, { 3, 1, 0 } },
  { kOwItemCape,     1, kStationBench, { kItemSilverBar, kOwItemGem }, { 4, 1, 0 } },
  { kOwItemTorch, 4, kStationNone, { kMatCoal, kMatStalk }, { 1, 1 } },
};

const int kOwRecipeCount = (int)(sizeof(kOwRecipes) / sizeof(kOwRecipes[0]));

int OwInvCount(const OwInv *v, uint8_t item) {
  int n = 0;
  for (int i = 0; i < kOwSlots; i++)
    if (v->item[i] == item)
      n += v->count[i];
  return n;  // Empty slots count 0, so item 0 returns 0.
}

bool OwCanCraft(const OwInv *v, const OwRecipe *r, uint8_t stations) {
  if (OwItem(r->out)->kind == kKindKey) return false;
  if (r->station != kStationNone && !(stations >> r->station & 1))
    return false;
  for (int i = 0; i < 3 && r->in[i]; i++)
    if (OwInvCount(v, r->in[i]) < r->in_count[i])
      return false;
  return true;
}

// True when `n` of `item` fit: empty slots plus the free space of matching stacks.
static bool OwRoomFor(const OwInv *v, uint8_t item, uint8_t n) {
  uint8_t max = OwItem(item)->max_stack;
  int room = 0;
  for (int i = 0; i < kOwSlots; i++) {
    if (!v->item[i])
      room += max;
    else if (v->item[i] == item && v->count[i] < max)
      room += max - v->count[i];
  }
  return (int)n <= room;
}

// Removes `n` of `item`, bag first then the hotbar, last slots first.
void OwInvRemove(OwInv *v, uint8_t item, uint8_t n) {
  if (OwItem(item)->kind == kKindKey) return;
  for (int s = kOwSlots - 1; s >= 0 && n; s--)
    if (v->item[s] == item) {
      uint8_t take = v->count[s] < n ? v->count[s] : n;
      v->count[s] -= take;
      n -= take;
      if (!v->count[s])
        v->item[s] = 0;
    }
}

bool OwCraft(OwInv *v, const OwRecipe *r, uint8_t stations) {
  if (!OwCanCraft(v, r, stations))
    return false;
  if (!OwRoomFor(v, r->out, r->out_count))  // Room first: the inputs stay until the output fits.
    return false;
  for (int i = 0; i < 3 && r->in[i]; i++)
    OwInvRemove(v, r->in[i], r->in_count[i]);
  for (uint8_t n = 0; n < r->out_count; n++)  // Room was checked, so every block lands.
    OwInvAdd(v, r->out);
  return true;
}