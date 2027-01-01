#include "test.h"
#include "ow_world.h"
#include "ow_fort.h"
#include "ow_story.h"
#include "ow_village.h"
#include "ow_well.h"
#include "ow_chasm.h"
#include "ow_egg.h"
#include "ow_boss.h"
#include <stdlib.h>

static void Placement(int seed) {
  OwWorldSetRules(kOwSmall | kOwLandmarks);
  CHECK(OwFortCount() == kFortLookout);
  OwFortSite old[kFortLookout];
  for (int i = 0; i < kFortLookout; i++) old[i] = *OwFortSiteAt(seed, i);
  OwWorldSetRules(kOwRulesNow);
  CHECK(OwFortCount() == kFortLookout + 1);
  const OwFortSite *s = OwFortSiteAt(seed, kFortLookout);
  int mid = s->x + 20, distance = abs(mid - kOwWorldCenter);
  int a = s->x - kLotYard - kLotRamp, b = s->x + 39 + kLotYard + kLotRamp;
  int family = OwSurfaceBiome(seed, mid);
  CHECK(distance >= 700 && distance <= 1800);
  CHECK(family == kSurfacePlains || family == kSurfaceForest);
  CHECK(OwInWorld(a) && OwInWorld(b));
  for (int i = 0; i < kFortLookout; i++) {
    const OwFortSite *o = OwFortSiteAt(seed, i);
    CHECK(o->x == old[i].x && o->y == old[i].y);
    CHECK(o->y > s->ground || o->x + OwFortDefAt(i)->w <= a || o->x - kFortApron > b);
    if (!i) CHECK(o->stump < a || o->stump > b);
  }
  int ex, ey;
  CHECK(!OwEggChest(seed, &ex, &ey) || ex < a || ex > b);
  for (int x = a, last = 0; x <= b; x++) {
    int left;
    CHECK(!OwVillageSite(seed, x, &left) && !OwChasmOpen(seed, x));
    CHECK(x != OwWellInRegion(seed, OwSurfaceRegion(seed, x)));
    int y = s->ground - kLotRamp;
    while (y <= s->ground + kLotRamp && (OwGenTile(seed, x, y) < kMatGrass || OwGenTile(seed, x, y) > kMatBedrock)) y++;
    if (x >= a + kLotRamp && x <= b - kLotRamp) {
      y = s->ground;
      CHECK(!OwPassable(OwGenTile(seed, x, y)));
      for (int j = 1; j <= 3; j++) CHECK(OwPassable(OwGenTile(seed, x, y - j)));
    }
    CHECK(y <= s->ground + kLotRamp && (!last || abs(last - y) <= 3));
    last = y;
  }
}

static void Captain(void) {
  OwBoss b;
  OwBossBegin(&b, kOwBossCaptain, kOwLookout, &(OwArena){.x1 = 23, .height = 8});
  b.players = 255;
  b.state = kBossWalk;
  b.body[0] = (OwBossBody){.x = 192 * 16, .dir = 1, .alive = 1};
  b.hp = b.hp_max = OwBossHp(kOwBossDefs[b.kind].hp, kOwPlayers);
  CHECK(b.hp == 124);
  for (int i = 0; i < 100; i++) OwBossStep(&b);
  CHECK(b.state == kBossCrouch);
  for (int i = 0; i < 40; i++) OwBossStep(&b);
  CHECK(b.state == kBossCharge);
  int x = b.body[0].x;
  OwBossStep(&b);
  CHECK(b.body[0].x == x + 40);
  for (int i = 0; i < 320 && b.state == kBossCharge; i++) OwBossStep(&b);
  CHECK(b.state == kBossDizzy && b.step == 2);
  OwBoss copy = b;
  for (int i = 0; i < 80; i++) {
    CHECK(b.state == kBossDizzy);
    OwBossStep(&b);
  }
  CHECK(b.state == kBossWalk);
  b = copy;
  for (int p = 0; p < kOwPlayers; p++) CHECK(OwBossHit(&b, p, 0, 8, false) == 8);
  CHECK(b.hp == 60);
  for (int i = 0; i < 80; i++) OwBossStep(&b);
  for (int i = 0; i < 45; i++) {
    CHECK(b.state == kBossCall && !b.shot[0].life);
    OwBossStep(&b);
  }
  CHECK(b.state == kBossWalk && b.shot[0].life && b.shot[1].life);
}

int main(void) {
  Captain();
  for (int seed = 1; seed <= 200; seed++) {
    Placement(seed);
    if (g_fail) { printf("seed %d\n", seed); return 1; }
  }
  puts("200 lookouts, both approaches clear");
  return 0;
}
