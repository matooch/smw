#include "ow_farm.h"
#include "ow_clock.h"
#include "ow_gen2.h"
#include "ow_rng.h"
#include <stddef.h>

typedef struct { uint8_t seed, product, days, gross; } Crop;
static const Crop crops[] = {
  {110, 110, 1, 3}, {111, 111, 2, 3}, {112, 112, 2, 4}, {113, 113, 3, 2},
  {123, kOwItemMushroom, 3, 1}, {124, kOwItemFlower, 6, 1}, {125, 126, 6, 1},
};

static const Crop *FindCrop(int seed) {
  for (unsigned i = 0; i < sizeof(crops) / sizeof(*crops); i++)
    if (crops[i].seed == seed) return crops + i;
  return NULL;
}

int OwCropProduct(int seed) {
  const Crop *c = FindCrop(seed);
  return c ? c->product : 0;
}

OwPlot *OwPlotAt(OwFarm *farm, int x, int y) {
  for (int i = 0; i < kFarmMax; i++) {
    OwPlot *p = farm->plots + i;
    if (p->flags && p->x == x && p->y == y) return p;
  }
  return NULL;
}

void OwUproot(OwFarm *farm, int x, int y) {
  OwPlot *p = OwPlotAt(farm, x, y);
  if (p) *p = (OwPlot){0};
}

int OwCropStage(const OwPlot *p, uint32_t clock) {
  if (!p->seed) return 0;
  if (!(p->flags & kWet)) return 1;
  // Water once. Count dawns since watering, including sleep and time spent away.
  uint32_t days = (clock - p->watered) / kOwDayFrames;
  days += clock % kOwDayFrames < p->watered % kOwDayFrames;
  return days + !!(p->flags & kCompost) >= FindCrop(p->seed)->days ? 3 : 2;
}

static bool Habitat(uint64_t world, int x, int y, int ground, int seed) {
  if ((ground == kMatMud) != (seed == 123)) return false;
  int surface = OwSurface2(world, x);
  OwBiomeId b = OwBiomeAt(world, x, y, surface);
  bool dark = y > surface + 30 || b == kBiomeIdNight;
  switch (seed) {
  case 110: return b == kBiomeIdPlains || b == kBiomeIdForest;
  case 111: return b == kBiomeIdPlains;
  case 112: return b == kBiomeIdPlains || b == kBiomeIdKingdom;
  case 113: case 123: return dark;
  case 124: return b == kBiomeIdLavaCave || b == kBiomeIdLavaLayer || y >= 420 || OwColumnVariant(world, x) == kVariantDesert;
  case 125: return OwColumnVariant(world, x) == kVariantSnow;
  default: return false;
  }
}

bool OwFarmUse(OwFarm *farm, OwInv *v, uint64_t world, int x, int y, int ground, uint32_t clock) {
  int item = OwInvSelectedItem(v);
  OwPlot *p = OwPlotAt(farm, x, y);
  if (!p) {
    if (item != 86 || (ground != kMatGrass && ground != kMatDirt && ground != kMatMud)) return false;
    for (int i = 0; i < kFarmMax; i++)
      if (!farm->plots[i].flags) {
        farm->plots[i] = (OwPlot){.x = x, .y = y, .flags = kTilled};
        return true;
      }
    return false; // Full. Mining the ground releases a slot. Never evict distant crops.
  }
  if (!p->seed) {
    if (!Habitat(world, x, y, ground, item) || !OwInvTakeSelected(v)) return false;
    p->seed = item;
    p->planted = clock;
  } else if (OwCropStage(p, clock) == 3) {
    const Crop *c = FindCrop(p->seed);
    OwInv next = *v; // Commit the entire yield or leave the plant standing.
    for (int i = 0; i < c->gross; i++)
      if (!OwInvAdd(&next, c->product)) return false;
    if (p->seed == 123 && !(OwHash3(world ^ p->planted, x, y) & 3) && !OwInvAdd(&next, 123)) return false;
    *v = next;
    *p = (OwPlot){.x = x, .y = y, .flags = kTilled};
  } else if (item == 87 && !(p->flags & kWet)) {
    p->watered = clock;
    p->flags |= kWet;
  } else if (item == 121 && !(p->flags & kCompost) && OwInvTakeSelected(v)) {
    p->flags |= kCompost;
  } else return false;
  return true;
}

int OwFoodHeal(int item) {
  static const uint8_t hp[] = {2, 4, 0, 0, 4, 8, 10, 6, 6, 4};
  return item >= 110 && item <= 119 ? hp[item - 110] : 0;
}

bool OwEat(OwMeal *m, OwInv *v) {
  int food = OwInvSelectedItem(v);
  if (m->wait || m->eating || !OwFoodHeal(food) || !OwInvTakeSelected(v)) return false;
  m->food = food;
  m->eating = 40;
  return true;
}

void OwMealTick(OwMeal *m, OwHp *hp) {
  if (m->wait) m->wait--;
  if (m->mining) m->mining--;
  if (m->armor) m->armor--;
  if (m->frost) m->frost--;
  if (!m->eating || --m->eating) return;
  if (hp->hp) {
    hp->hp += OwFoodHeal(m->food);
    if (hp->hp > OwHpMax(hp)) OwHpFill(hp);
    if (m->food == 117) m->mining = 7200;
    if (m->food == 118) m->armor = 7200;
    if (m->food == 119) m->frost = 3600;
  }
  m->food = 0;
  m->wait = 300;
}

uint32_t OwRest(uint32_t clock, OwHp *hp, int players) {
  for (int i = 0; i < players; i++) OwHpFill(hp + i);
  uint32_t start = clock - clock % kOwDayFrames;
  return start + (OwIsNight(clock) ? kOwDayFrames : kOwDayFrames * 3 / 5);
}
