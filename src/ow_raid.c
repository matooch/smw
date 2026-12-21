#include <stddef.h>
#include "ow_raid.h"
#include "ow_inv.h"
#include "ow_world.h"
#include "ow_rng.h"

bool OwRaidDue(uint64_t seed, int32_t left, uint32_t day) {
  return OwHash3(seed, left, day) % 5 == 0;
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
