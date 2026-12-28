#include "test.h"
#include "ow_clock.h"
#include "ow_craft.h"
#include "ow_farm.h"
#include "ow_items.h"
#include "ow_save.h"
#include <string.h>

static OwInv Held(int item) {
  return (OwInv){.item = {item}, .count = {1}};
}

static void Crops(void) {
  static const int rows[][5] = {
    // seed, ground, days, product, gross yield
    {110, kMatGrass, 1, 110, 3}, {111, kMatDirt, 2, 111, 3}, {112, kMatDirt, 2, 112, 4},
    {113, kMatDirt, 3, 113, 2}, {123, kMatMud, 3, 16, 1}, {124, kMatDirt, 6, 18, 1},
    {125, kMatDirt, 6, 126, 1},
  };
  int snow = 0;
  while (snow < 100000 && OwColumnVariant(1, snow) != kVariantSnow) snow += 100;
  CHECK(snow < 100000);
  for (int i = 0; i < 7; i++) {
    int seed = rows[i][0], ground = rows[i][1], days = rows[i][2];
    int x = seed == 125 ? snow : 17;
    int y = seed == 124 ? 470 : seed == 123 || seed == 113 ? 230 : OwSurface2(1, x);
    OwFarm f = {0};
    OwInv v = Held(86);
    CHECK(OwFarmUse(&f, &v, 1, x, y, ground, 0));
    v = Held(seed);
    CHECK(OwFarmUse(&f, &v, 1, x, y, ground, 12));
    CHECK(!v.item[0] && OwCropStage(f.plots, 8 * kOwDayFrames) == 1);
    v = Held(87);
    CHECK(OwFarmUse(&f, &v, 1, x, y, ground, 8 * kOwDayFrames + 5));
    uint32_t ripe = (8 + days) * kOwDayFrames;
    CHECK(OwCropStage(f.plots, ripe - 1) == 2 && OwCropStage(f.plots, ripe) == 3);
    memset(v.item, kOwDirt, sizeof(v.item));
    memset(v.count, 99, sizeof(v.count));
    CHECK(!OwFarmUse(&f, &v, 1, x, y, ground, ripe) && f.plots[0].seed == seed);
    v = Held(86);
    CHECK(OwFarmUse(&f, &v, 1, x, y, ground, ripe));
    CHECK(OwInvCount(&v, rows[i][3]) == rows[i][4] && !f.plots[0].seed);
  }
}

static void Storage(void) {
  static OwSaveData a, b;
  static uint8_t bytes[kOwWorldFileMax];
  OwInv v = Held(86);
  for (int i = 0; i < kFarmMax; i++) CHECK(OwFarmUse(&a.farm, &v, 1, i, 121, kMatDirt, 0));
  CHECK(!OwFarmUse(&a.farm, &v, 1, -1, 121, kMatGrass, 0));
  OwUproot(&a.farm, 1, 121);
  CHECK(OwFarmUse(&a.farm, &v, 1, -1, 121, kMatGrass, 0));
  v = Held(112);
  CHECK(OwFarmUse(&a.farm, &v, 1, 17, 121, kMatDirt, 0));
  v = Held(87);
  CHECK(OwFarmUse(&a.farm, &v, 1, 17, 121, kMatDirt, 0));
  v = Held(121);
  CHECK(OwFarmUse(&a.farm, &v, 1, 17, 121, kMatDirt, 1));
  v = Held(121);
  CHECK(!OwFarmUse(&a.farm, &v, 1, 17, 121, kMatDirt, 2) && v.count[0]);
  OwHp hp[2] = {{.hp = 5, .max = 20}, {.hp = 1, .max = 20}};
  CHECK(OwRest(0, hp, 2) == 21600);
  CHECK(OwRest(kOwDayFrames + 21599, hp, 2) == kOwDayFrames + 21600);
  CHECK(OwRest(21600, hp, 2) == kOwDayFrames);
  hp[0].hp = hp[1].hp = 1;
  a.clock = OwRest(24000, hp, 2);
  CHECK(hp[0].hp == 20 && hp[1].hp == 20 && a.clock == kOwDayFrames);
  a.seed = 1;
  for (int i = 0; i < 4; i++) a.hp[i] = a.hp_max[i] = 20;
  size_t n = OwSaveSerialise(&a, bytes, sizeof(bytes));
  CHECK(n && !OwSaveParse(bytes, n, 1, &b));
  CHECK(!memcmp(&a.farm, &b.farm, sizeof(a.farm)));
  CHECK(OwCropStage(&b.farm.plots[17], b.clock) == 3);
  OwSaveFree(&b);
}

static void Meals(void) {
  const int heal[] = {2, 4, 0, 0, 4, 8, 10, 6, 6, 4};
  for (int i = 0; i < 10; i++) {
    OwMeal m = {0};
    OwInv v = Held(110 + i);
    OwHp hp = {.hp = 1, .max = 20};
    CHECK(OwEat(&m, &v) == !!heal[i]);
    if (!heal[i]) continue;
    v = Held(110);
    for (int t = 0; t < 39; t++) OwMealTick(&m, &hp);
    CHECK(hp.hp == 1 && !OwEat(&m, &v));
    OwMealTick(&m, &hp);
    CHECK(hp.hp == 1 + heal[i] && m.wait == 300);
    CHECK(m.mining == (i == 7 ? 7200 : 0) && m.armor == (i == 8 ? 7200 : 0) && m.frost == (i == 9 ? 3600 : 0));
    for (int t = 0; t < 300; t++) {
      CHECK(!OwEat(&m, &v));
      OwMealTick(&m, &hp);
    }
    CHECK(OwEat(&m, &v));
  }
  for (int i = 0; i < kOwRecipeCount; i++) {
    const OwRecipe *r = &kOwRecipes[i];
    if (r->out == kOwItemLantern || r->out == kOwItemSwiftShoes || r->out == kOwItemMinerCharm)
      CHECK(OwRecipeVisible(r->out) && OwItem(r->out)->kind == kKindAccessory);
    if (r->out < 114 || r->out > 120) continue;
    CHECK(OwRecipeVisible(r->out));
    OwInv v = {0};
    for (int j = 0; j < 2; j++)
      for (int n = 0; n < r->in_count[j]; n++) OwInvAdd(&v, r->in[j]);
    CHECK(OwCanCraft(&v, r, 0) == (r->out == 119));
    CHECK(OwCraft(&v, r, 1 << kStationPot));
  }
}

TEST_MAIN(Crops(); Storage(); Meals();)
