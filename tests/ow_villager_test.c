#include "test.h"
#include "ow_villager.h"
#include "ow_village.h"
#include <string.h>

static void Run(void) {
  for (int design = 0; design < 24; design++) {
    for (int frame = 0; frame < 16; frame++) {
      const uint16_t *rows = kVillagerFrame[design][frame];
      CHECK(rows[31] != 0);  // Row zero is transparent.
      for (int prev = 0; prev < frame; prev++)
        CHECK(memcmp(rows, kVillagerFrame[design][prev], sizeof(kVillagerFrame[0][0])) != 0);
    }
  }
  int repeated = 0;
  static OwFolks folks;
  static const OwTowns none;
  for (int seed = 0; seed < 100; seed++) {
    OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 0));
    OwTown morning, evening;
    OwNpcStep(&morning, &folks, &none, seed, v.left - 100, v.floor - 16, 0, 0, NULL, NULL);
    OwNpcStep(&evening, &folks, &none, seed, v.left - 100, v.floor - 16, 0, 21000, NULL, NULL);
    CHECK(morning.count == evening.count && morning.count >= 3);
    for (int i = 0; i < morning.count; i++) {
      OwVillagerLook a = OwVillagerAppearance(&morning, i);
      OwVillagerLook b = OwVillagerAppearance(&evening, i);
      CHECK(a.design == b.design && a.skin == b.skin && a.cloth == b.cloth);
      for (int j = 0; j < i; j++) {
        OwVillagerLook other = OwVillagerAppearance(&morning, j);
        CHECK(memcmp(kVillagerFrame[a.design][0], kVillagerFrame[other.design][0],
                     sizeof(kVillagerFrame[0][0])) != 0);
        repeated += morning.actors[i].role == morning.actors[j].role;
      }
    }
  }
  CHECK(repeated > 0);
}
TEST_MAIN(Run())
