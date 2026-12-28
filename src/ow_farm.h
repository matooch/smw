#ifndef OW_FARM_H
#define OW_FARM_H
#include "ow_players.h"
#include "ow_hp.h"
#include "ow_inv.h"

enum { kFarmMax = 256, kTilled = 1, kWet = 2, kCompost = 4 };
typedef struct {
  int32_t x;
  uint32_t planted, watered;  // Clock frames. Wet flag distinguishes watering at time zero.
  uint16_t y;
  uint8_t seed, flags;
} OwPlot;

typedef struct {
  uint16_t wait, mining, armor, frost;
  uint8_t food, eating;
} OwMeal;

typedef struct {
  OwPlot plots[kFarmMax];
  OwMeal meals[kOwPlayers];  // Global player numbers, independent of zone slot.
} OwFarm;

OwPlot *OwPlotAt(OwFarm *farm, int x, int y);
void OwUproot(OwFarm *farm, int x, int y);
int OwCropProduct(int seed);
int OwCropStage(const OwPlot *plot, uint32_t clock); // 0 bare, 1 dry, 2 growing, 3 ripe.
bool OwFarmUse(OwFarm *farm, OwInv *v, uint64_t world, int x, int y, int ground, uint32_t clock);
int OwFoodHeal(int item);
bool OwEat(OwMeal *meal, OwInv *v);
void OwMealTick(OwMeal *meal, OwHp *hp);
uint32_t OwRest(uint32_t clock, OwHp *hp, int players);
#endif
