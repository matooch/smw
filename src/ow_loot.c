#include "ow_loot.h"
#include "ow_gen2.h"
#include "ow_inv.h"
#include "ow_items.h"

static uint8_t OreAt(int row) {  // The best one that lies there, see kOres.
  return row < 130 ? kMatCoal : row < 180 ? kMatCopper : row < 250 ? kMatIron : row < 330 ? kMatSilver : row < 450 ? kMatGold : kMatNova;
}

OwLoot OwLootRoll(uint32_t h, int hp, int row) {
  static const uint8_t food[] = {110, 111, 112, 114};  // Berries, root, grain, bread.
  static const uint8_t power[] = {kOwItemCape, kOwItemFlower, kOwItemIceFlower};
  int roll = h % 1000;
  uint32_t pick = h / 1000;
  if (roll < 25) return (OwLoot){kOwItemMushroom, 1, 0};
  if (roll < 65) return (OwLoot){0, 0, 5};
  if (roll < 95) return (OwLoot){kOwItemTorch, 1, 0};
  if (roll < 135) return (OwLoot){food[pick % sizeof(food)], 1, 0};
  if (roll < 165) return (OwLoot){OreAt(row), 1, 0};
  if (roll < 169 && hp >= kLootTough) return (OwLoot){power[pick % sizeof(power)], 1, 0};
  return (OwLoot){0};
}
