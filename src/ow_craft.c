// Open-world recipes and pure crafting (ticket 038). Pure; see ow_craft.h.
#include "ow_craft.h"
#include "ow_items.h"
#include "ow_gen2.h"

static const uint8_t kStationBlocks[] = {
  [kStationBench] = kMatBench, [kStationFurnace] = kMatFurnace,
  [kStationAnvil] = kMatAnvil, [kStationPot] = kMatPot, [kStationCharm] = kMatCharmTable,
};

const char *OwStationName(uint8_t station) {
  if (!station) return "HAND";
  return OwItem(kStationBlocks[station])->name;
}

uint8_t OwStationBlock(uint8_t station) { return kStationBlocks[station]; }

uint8_t OwStationIndex(uint8_t tile) {
  if (tile == kMatVillageBench) tile = kMatBench;
  for (unsigned i = 1; i < sizeof(kStationBlocks); i++)
    if (tile == kStationBlocks[i]) return i;
  return 0;
}

uint8_t OwStationOf(uint8_t tile) {
  int station = OwStationIndex(tile);
  return station ? 1u << station : 0;
}

uint8_t OwStationsNear(int x, int y, uint8_t (*tile)(int, int)) {
  enum { radius = 6 };
  uint8_t mask = 0;
  for (int dy = -radius; dy <= radius; dy++)
    for (int dx = -radius; dx <= radius; dx++) {
      if (dx * dx + dy * dy > radius * radius) continue;
      mask |= OwStationOf(tile(x + dx, y + dy));
    }
  return mask;
}

// Keep each station contiguous for left/right navigation.
const OwRecipe kOwRecipes[] = {
  // Hand
  { kOwItemWoodPick, 1, kStationNone, { 52 }, { 3 } },  // WOOD PICK
  { 24, 1, kStationNone, { 3, 2 }, { 8, 4 } },  // BENCH
  { 20, 4, kStationNone, { 19, 59 }, { 1, 1 } },  // TORCH
  { 52, 4, kStationNone, { 23 }, { 1 } },  // PLANK
  { 52, 2, kStationNone, { 59 }, { 1 } },  // PLANK
  { 9, 1, kStationNone, { 8 }, { 4 } },  // ICE
  { 103, 4, kStationNone, { 90 }, { 3 } },  // ROPE
  { 121, 4, kStationNone, { 7, 90 }, { 2, 2 } },  // COMPOST
  { 54, 2, kStationNone, { 52 }, { 1 } },  // WOOD WALL
  { kOwItemStoneWall, 2, kStationNone, { 3 }, { 1 } },  // STONE WALL
  { 145, 2, kStationNone, { 26 }, { 1 } },  // BRICK WALL
  { 146, 2, kStationNone, { 99 }, { 1 } },  // S.BRICK WALL
  { 147, 2, kStationNone, { 4 }, { 1 } },  // SAND WALL
  { kOwItemWindow, 2, kStationNone, { 27 }, { 1 } },  // WINDOW
  { 88, 1, kStationNone, { 59, 90 }, { 3, 2 } },  // SLINGSHOT
  { 119, 1, kStationNone, { 110, 8 }, { 2, 2 } },  // SNOW CONE
  // Bench
  { 25, 1, kStationBench, { 3 }, { 20 } },  // FURNACE
  { 104, 1, kStationBench, { 33, 3 }, { 4, 10 } },  // ANVIL
  { 105, 1, kStationBench, { 32, 6 }, { 3, 4 } },  // COOK POT
  { 99, 4, kStationBench, { 3, 5 }, { 4, 2 } },  // STONE BRICK
  { 53, 4, kStationBench, { 60, 52 }, { 1, 2 } },  // ROOF
  { 100, 2, kStationBench, { 52, 59 }, { 1, 1 } },  // FENCE
  { 55, 1, kStationBench, { 52 }, { 6 } },  // DOOR
  { 56, 1, kStationBench, { 52, 90, 60 }, { 4, 6, 1 } },  // BED
  { 57, 1, kStationBench, { 52, 32 }, { 8, 1 } },  // CHEST
  { 101, 1, kStationBench, { 27, 20 }, { 1, 1 } },  // LAMP
  { 102, 1, kStationBench, { 52, 59 }, { 2, 1 } },  // SIGN
  { 108, 1, kStationBench, { 52, 32 }, { 6, 1 } },  // TROUGH
  { 109, 1, kStationBench, { 52, 90 }, { 4, 6 } },  // NEST
  { kOwItemBlueprint, 1, kStationBench, { 52, 90 }, { 2, 2 } },  // BLUEPRINT
  { 107, 1, kStationBench, { 52, 90, 33 }, { 10, 12, 5 } },  // TOWN BANNER
  { 48, 1, kStationBench, { 32 }, { 6 } },  // COPPER PICK
  { 40, 1, kStationBench, { 32, 3 }, { 2, 1 } },  // COP. SHOVEL
  { 44, 1, kStationBench, { 32, 3 }, { 2, 1 } },  // COPPER AXE
  { 36, 1, kStationBench, { 32 }, { 2 } },  // COPPER SWORD
  { 86, 1, kStationBench, { 32, 59 }, { 1, 1 } },  // HOE
  { 87, 1, kStationBench, { 32 }, { 2 } },  // WATER CAN
  { 30, 3, kStationBench, { 19, 33 }, { 1, 1 } },  // BOMB
  { 89, 2, kStationBench, { 30, 9 }, { 1, 3 } },  // FROST BOMB
  { 76, 1, kStationBench, { 32, 90 }, { 4, 2 } },  // COPPER HELM
  { 81, 1, kStationBench, { 32, 90 }, { 6, 4 } },  // COPPER VEST
  { 16, 1, kStationBench, { 60, 110 }, { 4, 1 } },  // MUSHROOM
  { 130, 1, kStationBench, { 27, 96, 90 }, { 2, 4, 3 } },  // REED MASK
  // Furnace
  { 32, 1, kStationFurnace, { 10 }, { 3 } },  // COPPER BAR
  { 33, 1, kStationFurnace, { 11 }, { 3 } },  // IRON BAR
  { 34, 1, kStationFurnace, { 12 }, { 3 } },  // SILVER BAR
  { 35, 1, kStationFurnace, { 13 }, { 3 } },  // GOLD BAR
  { 71, 1, kStationFurnace, { 31, 19 }, { 3, 1 } },  // NOVA BAR
  { 26, 2, kStationFurnace, { 6 }, { 2 } },  // BRICK
  { 27, 1, kStationFurnace, { 4 }, { 2 } },  // GLASS
  // Anvil
  { 106, 1, kStationAnvil, { 34, 27, 52 }, { 3, 4, 6 } },  // CHARM TABLE
  { 49, 1, kStationAnvil, { 33, 48 }, { 6, 1 } },  // IRON PICK
  { 41, 1, kStationAnvil, { 33, 40, 52 }, { 4, 1, 2 } },  // IRON SHOVEL
  { 45, 1, kStationAnvil, { 33, 44, 52 }, { 4, 1, 2 } },  // IRON AXE
  { 37, 1, kStationAnvil, { 33, 36 }, { 4, 1 } },  // IRON SWORD
  { 50, 1, kStationAnvil, { 34, 49 }, { 6, 1 } },  // SILVER PICK
  { 42, 1, kStationAnvil, { 34, 41, 52 }, { 4, 1, 2 } },  // SIL. SHOVEL
  { 46, 1, kStationAnvil, { 34, 45, 52 }, { 4, 1, 2 } },  // SILVER AXE
  { 38, 1, kStationAnvil, { 34, 37 }, { 4, 1 } },  // SILVER SWORD
  { 51, 1, kStationAnvil, { 35, 50 }, { 6, 1 } },  // GOLD PICK
  { 43, 1, kStationAnvil, { 35, 42, 52 }, { 4, 1, 2 } },  // GOLD SHOVEL
  { 47, 1, kStationAnvil, { 35, 46, 52 }, { 4, 1, 2 } },  // GOLD AXE
  { 39, 1, kStationAnvil, { 35, 38 }, { 4, 1 } },  // GOLD SWORD
  { 75, 1, kStationAnvil, { 71, 51 }, { 6, 1 } },  // NOVA PICK
  { 73, 1, kStationAnvil, { 71, 43, 52 }, { 4, 1, 2 } },  // NOVA SHOVEL
  { 74, 1, kStationAnvil, { 71, 47, 52 }, { 4, 1, 2 } },  // NOVA AXE
  { 72, 1, kStationAnvil, { 71, 39 }, { 4, 1 } },  // NOVA SWORD
  { 28, 1, kStationAnvil, { 33 }, { 2 } },  // HAMMER
  { 29, 1, kStationAnvil, { 34 }, { 2 } },  // BOOMERANG
  { kOwItemPipe, 2, kStationAnvil, { 33, 32 }, { 6, 4 } },  // PIPE: a way there and back.
  { 77, 1, kStationAnvil, { 33, 90, 76 }, { 4, 2, 1 } },  // IRON HELM
  { 82, 1, kStationAnvil, { 33, 90, 81 }, { 6, 4, 1 } },  // IRON VEST
  { 78, 1, kStationAnvil, { 34, 90, 77 }, { 4, 2, 1 } },  // SILVER HELM
  { 83, 1, kStationAnvil, { 34, 90, 82 }, { 6, 4, 1 } },  // SILVER VEST
  { 79, 1, kStationAnvil, { 35, 90, 78 }, { 4, 2, 1 } },  // GOLD HELM
  { 84, 1, kStationAnvil, { 35, 90, 83 }, { 6, 4, 1 } },  // GOLD VEST
  { 80, 1, kStationAnvil, { 71, 90, 79 }, { 4, 2, 1 } },  // NOVA HELM
  { 85, 1, kStationAnvil, { 71, 90, 84 }, { 6, 4, 1 } },  // NOVA VEST
  { 128, 1, kStationAnvil, { 27, 33, 113 }, { 2, 1, 2 } },  // LANTERN
  { kOwItemLifeHeart, 1, kStationAnvil, { 32, 33, 91 }, { 6, 6, 10 } },  // LIFE HEART, see OwHeartLimit.
  // Cook pot
  { 114, 2, kStationPot, { 112 }, { 3 } },  // BREAD
  { 115, 1, kStationPot, { 111, 60 }, { 1, 1 } },  // STEW
  { 116, 1, kStationPot, { 112, 110 }, { 2, 4 } },  // BERRY PIE
  { 117, 1, kStationPot, { 111, 113 }, { 2, 1 } },  // MINER SOUP
  { 118, 1, kStationPot, { 111, 91 }, { 2, 2 } },  // SHELL BROTH
  { 120, 1, kStationPot, { 110, 112 }, { 2, 1 } },  // HATCH FEED
  // Charm table
  { 17, 1, kStationCharm, { 34, 14, 92 }, { 4, 1, 4 } },  // CAPE
  { 18, 1, kStationCharm, { 35, 14, 95 }, { 3, 1, 2 } },  // FLOWER
  { 126, 1, kStationCharm, { 34, 14, 9 }, { 3, 1, 8 } },  // ICE FLOWER
  { 127, 1, kStationCharm, { 34, 92, 98 }, { 2, 2, 4 } },  // SWIFT SHOES
  { 129, 1, kStationCharm, { 34, 97, 93 }, { 4, 1, 2 } },  // MINER CHARM
  { 131, 1, kStationCharm, { 34, 9, 94 }, { 3, 12, 3 } },  // FROST CHARM
};

// Remove an output here when its gameplay is available.
bool OwRecipeVisible(uint8_t out) {
  static const uint8_t pending[] = {
    88, 89,                     // ranged weapons
    126, 130, 131,              // ice flower and accessories
  };
  for (unsigned i = 0; i < sizeof(pending); i++)
    if (out == pending[i]) return false;
  return true;
}

const int kOwRecipeCount = (int)(sizeof(kOwRecipes) / sizeof(kOwRecipes[0]));

int OwInvCount(const OwInv *v, uint8_t item) {
  int n = 0;
  for (int i = 0; i < kOwSlots; i++)
    if (v->item[i] == item)
      n += v->count[i];
  return n;  // Empty slots count 0, so item 0 returns 0.
}

bool OwHeartLimit(const OwInv *v, int out, int max_hp) {
  return out == kOwItemLifeHeart && max_hp + 2 * OwInvCount(v, kOwItemLifeHeart) >= 14;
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
  v->hand = 0;
  for (int i = 0; i < 3 && r->in[i]; i++)
    OwInvRemove(v, r->in[i], r->in_count[i]);
  for (uint8_t n = 0; n < r->out_count; n++)  // Room was checked, so every block lands.
    OwInvAdd(v, r->out);
  return true;
}