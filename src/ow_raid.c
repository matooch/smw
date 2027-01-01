#include <stddef.h>
#include "ow_raid.h"
#include "ow_inv.h"
#include "ow_world.h"
#include "ow_rng.h"
#include "ow_spawn.h"

uint8_t OwRaidSprite(int keys, int member, uint32_t roll) {
  static const uint8_t pool[] = {kOwSprGoomba, kOwSprKoopaGreen, kOwSprKoopaRed, kOwSprRex,
                                 kOwSprSpiny, kOwSprBobOmb, kOwSprCharginChuck};
  if (!member) return keys < 2 ? kOwSprKoopaGreen : kOwSprCharginChuck;
  return pool[roll % (keys >= 6 ? 7 : keys >= 4 ? 6 : keys >= 2 ? 4 : 2)];
}

int OwRaidCaptainHp(int keys) {
  return OwEnemyBySprite(OwRaidSprite(keys, 0, 0))->hp + 3 + (keys >= 2 ? 3 * keys : 0);
}

int OwRaidReward(int keys, int residents) {
  return 30 + 15 * keys + 10 * residents;
}

int OwRaidCount(int base, unsigned players) {
  int n = base + __builtin_popcount(players) - 1;
  return n > 12 ? 12 : n;
}

bool OwRaidDue(uint64_t seed, int32_t left, uint32_t day) {
  return day >= 2 && OwHash3(seed, left, day) % 5 == 0;
}

// Same difference as OwStoreDiff, including placements still pending in
// the live window. A mined cell, generated wall or furnishing never qualifies.
bool OwRaidTarget(const OwVillage *v, int x, int y, uint8_t current, uint8_t generated) {
  // Autotiling alone can turn a grass top into dirt or vice versa.
  if ((current == kOwGrass || current == kOwDirt) &&
      (generated == kOwGrass || generated == kOwDirt)) return false;
  return v->count && x >= v->left && x <= v->right && y >= v->floor - 7 &&
         y <= v->floor + 2 && current != generated && OwItemIsBlock(current);
}

OwRaid *OwRaidFreeSlot(OwRaids *raids, uint32_t night) {
  for (int i = 0; i < kRaidSites; i++)
    if (raids->sites[i].night != night) return &raids->sites[i];
  return NULL;
}

OwRaid *OwRaidFind(OwRaids *raids, int32_t left, uint32_t night) {
  for (int i = 0; i < kRaidSites; i++) {
    OwRaid *r = &raids->sites[i];
    if (night && r->night == night && r->left == left) return r;
  }
  return NULL;
}

bool OwRaidClosed(OwRaids *raids, int32_t left, uint32_t clock) {
  OwRaid *r = OwRaidFind(raids, left, clock / kOwDayFrames);
  return !OwIsNight(clock) && r && r->survivors;
}
