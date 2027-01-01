#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"  // Ticket 281: whoever is added to, snapshots and hashes take the bytes.
#include "ow_npc.h"
#include "ow_dialogue.h"
#include "ow_jobs.h"
#include "ow_haunt.h"
#include "ow_yoshi.h"
#pragma GCC diagnostic pop
#include "test.h"
#include "ow_clock.h"
#include "ow_npc.h"
#include "ow_village.h"
#include "ow_world.h"
#include <stdlib.h>
#include <string.h>

static void Run(void) {
  uint64_t seed = 1234;
  OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 0));
  CHECK(v.count >= 3);
  int x0 = v.left - 100, y0 = v.floor - 16;
  OwTown town, other;
  static OwFolks folks;
  static const OwTowns none;
  int seen = 0, prev[5] = {0};
  for (int tick = 0; tick <= kOwDayFrames; tick++) {
    OwNpcStep(&town, &folks, &none, seed, x0, y0, 0, tick, NULL, NULL);
    CHECK(town.count >= 2 && town.count <= 5 && town.count <= v.count);
    CHECK(town.left == v.left && town.floor == v.floor);
    for (int i = 0; i < town.count; i++) {
      const OwNpc *a = &town.actors[i];
      CHECK(a->home == i && a->role < kNpcRoles);
      CHECK(a->x >= 0 && a->x <= (v.right - v.left) * 16);
      if (tick) CHECK(abs(a->x - prev[i]) <= 1);
      prev[i] = a->x;
      seen |= 1 << a->state;
      OwPersona who = OwPersonaOf(seed, v.left, i, town.count, 0);
      int bed = OwHasTrait(&who, kTraitNightOwl) ? 80 : 60;
      if (OwDayPhase(tick) >= bed) CHECK(a->state == kNpcInside);
      if (OwDayPhase(tick) < bed - 1) CHECK(a->state != kNpcInside);
      if (a->state == kNpcInside || tick % kOwDayFrames == 0)
        CHECK(a->x == (v.houses[i].left - v.left) * 16);
      int x = (v.left - x0) * 16 + a->x + 8;
      CHECK(OwNpcTalkTarget(&town, x0, y0, x, 256) == a);
    }
    int x = (town.left - x0) * 16 + town.actors[0].x + 8;
    CHECK(OwNpcTalkTarget(&town, x0, y0, x - 16, 256) == town.actors);
    CHECK(!OwNpcTalkTarget(&town, x0, y0, x - 17, 256));
    if (tick % 301 == 0) {
      // Reconstruct from either extremity of the village, with no prior state.
      OwNpcStep(&other, &folks, &none, seed, v.right, y0, 0, tick, NULL, NULL);
      CHECK(!memcmp(&town, &other, sizeof town));
      OwNpcStep(&other, &folks, &none, seed, v.left - kOwWindowW + 1, y0, 0, tick, NULL, NULL);
      CHECK(!memcmp(&town, &other, sizeof town));
    }
  }
  CHECK(seen == 15);
  OwNpcStep(&town, &folks, &none, seed, v.right + 1, y0, 0, 0, NULL, NULL);
  CHECK(!town.count);
  OwNpcStep(&town, &folks, &none, seed, x0, v.floor + 1, 0, 0, NULL, NULL);
  CHECK(!town.count);
}

TEST_MAIN(Run())
