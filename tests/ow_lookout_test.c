#include "test.h"
#include "ow_world.h"
#include "ow_fort.h"
#include "ow_story.h"
#include "ow_village.h"
#include "ow_well.h"
#include "ow_chasm.h"
#include "ow_egg.h"
#include "ow_boss.h"
#include "ow_side.h"
#include <stdlib.h>

static void Placement(int seed) {
  OwWorldSetRules(kOwSmall | kOwLandmarks);
  CHECK(OwFortCount() == kFortLookout);
  OwWorldSetRules(kOwSmall | kOwLandmarks | kOwLookouts | kOwTroves);
  CHECK(OwFortCount() == kFortNest);
  OwFortSite old[kFortNest];
  for (int i = 0; i < kFortNest; i++) old[i] = *OwFortSiteAt(seed, i);
  OwWorldSetRules(kOwRulesNow);
  CHECK(OwFortCount() == kFortMax);
  for (int f = kFortLookout; f <= kFortWreck; f += kFortWreck - kFortLookout) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    int mid = s->x + 20, distance = abs(mid - kOwWorldCenter);
    int a = s->x - kLotYard - kLotRamp, b = s->x + 39 + kLotYard + kLotRamp;
    int family = OwSurfaceBiome(seed, mid);
    CHECK(distance >= (f == kFortLookout ? 700 : 500) && distance <= 1800);
    if (f == kFortLookout) CHECK(family == kSurfacePlains || family == kSurfaceForest);
    CHECK(OwInWorld(a) && OwInWorld(b));
    for (int i = 0; i < f; i++) {
      const OwFortSite *o = OwFortSiteAt(seed, i);
      if (i <= kFortLookout) CHECK(o->x == old[i].x && o->y == old[i].y);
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
}

// The cloud nest: in open sky, its beanstalk on free ground that can be walked up to from both sides.
static void Nest(int seed) {
  const OwFortSite *s = OwFortSiteAt(seed, kFortNest);
  const OwFortDef *d = OwFortDefAt(kFortNest);
  int a = s->x - 13, b = s->x - kFortApron, left, sx, sy;
  CHECK(abs(s->x + d->w / 2 - kOwWorldCenter) >= 500);
  CHECK(OwInWorld(a - 30) && OwInWorld(s->x + d->w + 30));
  for (int x = a; x < s->x + d->w; x++) {
    CHECK(OwSurfaceBiome(seed, x) == kSurfaceSky && OwSurface2(seed, x) >= s->y + d->h + 12);
    CHECK(!OwVillageSite(seed, x, &left) && !OwFortHouseNear(seed, x, 0));
  }
  for (int i = 0; i < kFortNest; i++) {
    const OwFortSite *o = OwFortSiteAt(seed, i);
    const OwFortDef *e = OwFortDefAt(i);
    CHECK(o->x - 13 > s->x + d->w || o->x + e->w < a || o->y > s->y + d->h || o->y + e->h < s->y);
  }
  for (int x = a - 6; x <= b + 6; x++) CHECK(!OwChasmOpen(seed, x) && x != OwWellInRegion(seed, OwSurfaceRegion(seed, x)));
  // From the ground up to the apron there is always another cap in reach.
  int ground = OwSurface2(seed, s->stump - 6), last = ground;
  for (int y = ground - 1; y > s->y + d->entry; y--)
    if (OwGenTile(seed, a + 1, y) == kMatCap) {
      CHECK(last - y <= 3);
      last = y;
    }
  CHECK(last == s->y + d->entry + 1);
  CHECK(OwFortAt(seed, s->x - 4, s->y + d->entry, &sx, &sy) == kFortNest + 1 && OwPassable(OwGenTile(seed, s->x - 4, s->y + d->entry)));
}

static void CloudGuy(void) {
  OwBoss b;
  OwBossBegin(&b, kOwBossCloudGuy, kOwNest, &(OwArena){.x1 = 25, .height = 11});
  b.players = 1, b.state = kBossWalk, b.hp = b.hp_max = 40, b.px[0] = 80, b.py[0] = -48;
  OwCloudGuyBegin(&b);
  const OwFortDef *d = OwFortDefAt(kFortNest);
  const OwFortRoom *r = &d->room[d->rooms - 2];
  for (int c = 0; c < kNestClouds; c++)  // The room's own.
    for (int i = -1; i <= 4; i++)
      CHECK((d->map[r->y + 11 + kNestCloud[c].y / 16][r->x + kNestCloud[c].x / 16 + i] == '#') == (i >= 0 && i < 4));
  static const uint8_t calm[] = {kBossCrouch, kBossCharge, kBossWalk, kBossLeap, kBossDizzy, kBossCall, kBossWalk};
  static const uint8_t angry[] = {kBossCrouch, kBossCharge, kBossWalk, kBossTremble, kBossLand, kBossWalk, kBossLeap, kBossDizzy, kBossCall, kBossWalk};
  for (int round = 0; round < 4; round++) {
    const uint8_t *want = round < 2 ? calm : angry;
    if (round == 2) b.hp = 19;
    int eggs = 0, warned = 0, laughed = 0, shown = 0;
    for (int i = 0, n = round < 2 ? 7 : 10; i < n; i++) {
      for (int t = 0, was = b.state; b.state == was && !(was == kBossWalk && want[i] == kBossWalk && !b.timer && t); t++) {
        warned = OwCloudGuyEgg(&b) ? warned + 1 : warned;
        laughed += was == kBossDizzy, shown += was == kBossTremble;
        OwBossStep(&b);
        if (b.events & kBossEvScrape && was == kBossWalk && b.state == was) {
          CHECK(warned >= kGuyEggShown);
          eggs++, warned = 0;
        }
        CHECK(t < 400);
      }
      CHECK(b.state == want[i]);
    }
    CHECK(eggs == 3 * kGuyEggs && laughed == 90 && shown == (round < 2 ? 0 : 60));
  }
  while (b.state != kBossDizzy) OwBossStep(&b);
  CHECK(OwBossHit(&b, 0, 0, 8, false) == 8);
  while (b.hp) { b.hit_wait[0] = 0; OwBossHit(&b, 0, 0, 8, false); }
  CHECK(b.state == kBossBeaten);
}

static void Swarm(void) {
  OwBoss b;
  OwBossBegin(&b, kOwBossSwarm, kOwWreck, &(OwArena){.x1 = 25, .height = 9});
  b.players = 1, b.state = kBossWalk, b.body[0].alive = 1;
  b.hp = b.hp_max = kOwBossDefs[b.kind].hp;
  CHECK(b.hp == 27 && OwBossHp(b.hp, 2) == 43 && OwSwarmSize(&b) == 12);
  for (int bay = 0; bay < 4; bay++) {
    b.px[0] = 100 + 72 * bay;
    if (bay == 2) b.hp = 12;
    const int states[] = {kBossWalk, kBossLeap, kBossCrouch, kBossCharge, kBossDizzy};
    const int frames[] = {90, 36, 45, 32, 80};
    for (int s = 0; s < 5; s++)
      for (int t = 0; t < frames[s]; t++) {
        CHECK(b.state == states[s]);
        int x = b.body[0].x;
        OwBossStep(&b);
        if (s == 3) CHECK(abs(b.body[0].x - x) == 40);
        for (int i = 0, fx, fy; i < OwSwarmSize(&b); i++) {
          OwSwarmFish(&b, i, &fx, &fy);
          CHECK(fx >= 24 && fx <= 392 && fy >= -72 && fy <= -8);
          CHECK(fy <= -56 || fx <= 120 || (fx >= 168 && fx <= 248) || fx >= 296);
          CHECK(OwSwarmTouches(&b, fx, fy, 1, 1));
        }
      }
  }
  CHECK(OwSwarmSize(&b) == 6);
  b.state = kBossDizzy;
  CHECK(OwBossHit(&b, 0, 0, 6, false) == 6 && OwSwarmSize(&b) == 3);
  CHECK(!OwBossHit(&b, 0, 0, 6, false));
  for (int i = 0; i < kBossHitWait; i++) OwBossStep(&b);
  CHECK(OwBossHit(&b, 0, 0, 6, false) == 6 && !OwSwarmSize(&b) && b.state == kBossBeaten);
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
  CloudGuy();
  Swarm();
  for (int seed = 1; seed <= 200; seed++) {
    Placement(seed);
    Nest(seed);
    if (g_fail) { printf("seed %d\n", seed); return 1; }
  }
  puts("200 worlds: lookout, nest and wreck, both approaches clear");
  return 0;
}
