#include "test.h"
#include "ow_items.h"
#include "ow_story.h"
#include "ow_landmark.h"
#include "ow_chasm.h"
#include "ow_egg.h"
#include "ow_fort.h"
#include "ow_save.h"
#include "ow_scene.h"
#include "ow_well.h"
#include "ow_yoshi.h"
#include <stdlib.h>
#include <string.h>

// Captured on 90d2ae7, all 512 rows, including negative and partial chunks.
static void Legacy(void) {
  static const uint32_t expected[] = {0, 0xc4f4d6c7, 0xcb15c6e7, 0x16a948a5, 0x3d041bef};
  for (int seed = 1; seed <= 4; seed++) {
    OwWorldSetRules(seed);
    uint32_t h = 2166136261u;
    for (int x = -55; x < 75; x++)
      for (int y = 0; y < 16; y++) {
        uint8_t a[32][32];
        OwWorldChunk(seed, x, y, a);
        for (int i = 0; i < 1024; i++) h = (h ^ a[i/32][i%32]) * 16777619u;
      }
    printf("legacy seed %d: %08x\n", seed, h);
    CHECK(h == expected[seed]);
  }
}

static void Reload(int seed, OwLandmark a) {
  static OwSaveData in, out;
  static uint8_t data[kOwWorldFileMax];
  in.seed = seed;
  in.rules = OwWorldRules();
  in.window_y0 = 105;
  int x = a.x - 3, y = a.y - 13;
  OwChest *c = OwChestOpen(&in.chests, seed, x, y);
  CHECK(c && c->count[0]);
  OwChestMove(c, &in.inv[0], NULL, 0, 0);
  OwChestMove(c, &in.inv[0], NULL, 0, 1);
  for (int i = 0; i < 2; i++) {
    if (i) in.found |= OwStoryBit(OwLandmarkFort(seed, a.x + 3, in.found));
    size_t n = OwSaveSerialise(&in, data, sizeof(data));
    CHECK(n && !OwSaveParse(data, n, seed, &out));
    CHECK(out.rules == in.rules && out.found == in.found && !!out.found == i);
    OwChest *empty = OwChestOpen(&out.chests, seed, x, y);
    CHECK(out.inv[0].count[0] && out.inv[0].count[1] && !empty->count[0] && !empty->count[1]);
    OwSaveFree(&out);
  }
  unsigned found = in.found;
  for (int i = 1; i < kOwKeyCount; i++) {
    int bit = OwStoryBit(OwLandmarkFort(seed, a.x, found));
    CHECK(bit && !(bit & found));
    found |= bit;
  }
  CHECK(found == kOwAllKeys && !OwLandmarkFort(seed, a.x, found));
  printf("chest and spyglass reload seed %d, found %u\n", seed, in.found);
}

static void CheckSite(int seed, OwLandmark a) {
  int x = a.x, y = a.y, k = a.kind, ex, ey;
  CHECK(abs(x - 16) > 205 && abs(x - OwVillageAt(seed, OwNearestVillageStart(seed, 16)).left + 2) > 205);
  CHECK(!OwEggChest(seed, &ex, &ey) || abs(ex - x) > 5);
  CHECK(!OwFortHouseNear(seed, x, 5));
  for (int f = 0; f < OwFortCount(); f++) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    CHECK(abs(s->stump - x) > 9);
    CHECK(x + 5 < s->x - kFortApron || x - 5 >= s->x + OwFortDefAt(f)->w);
  }
  for (int i = x - 5; i <= x + 5; i++) {
    CHECK(OwInWorld(i) && !OwVillageAt(seed, i).count && !OwChasmOpen(seed, i));
    CHECK(i != OwWellInRegion(seed, OwSurfaceRegion(seed, i)));
    if (k == kCamp || k == kGeode || k == kForge) {
      CHECK(!OwOutpostAt(seed, i).count);
      for (int j = y - 8; j <= y + 3; j++)
        CHECK(OwBiomeAt(seed, i, j, OwSurface2(seed, i)) == (k == kCamp ? kBiomeIdUpperCaverns : k == kGeode ? kBiomeIdDeepCaverns : kBiomeIdLavaLayer));
    } else CHECK(OwStyleOf(seed, i) == (k == kTower ? kStyleMeadow : k == kCaravan ? kStyleDesert : k == kElder ? kStyleForest :
                                          k == kCrater ? kStyleNight : k == kGiant ? kStyleSnow : kStyleSky));
  }
  // Approach through open space on foot, on a rope, or through mineable blocks.
  if (k == kTower || k == kElder) {
    for (int i = -5; i <= 5; i++) CHECK(OwPassable(OwGenTile(seed, x + i, y - 1)));
    for (int j = 1; j <= 13; j++) CHECK(OwGenTile(seed, x, y - j) == kMatRope);
    CHECK(OwGenTile(seed, x - 3, y - 13) == kMatChest);
    if (k == kTower) CHECK(OwGenTile(seed, x + 3, y - 13) == kMatSign);
  } else if (k == kCamp) {
    CHECK(OwGenTile(seed, x + 2, y - 1) == kMatSign && OwGenTile(seed, x - 4, y - 1) == kMatChest);
    for (int i = -5; i <= 5; i++) CHECK(OwPassable(OwGenTile(seed, x + i, y - 1)));
  } else if (k == kCaravan) {
    for (int i = -2; i <= 2; i += 2) {
      CHECK(OwGenTile(seed, x + i, y + 3) == kMatChest);
      for (int j = -2; j < 3; j++) CHECK(OwDigFrames(OwGenTile(seed, x + i, y + j), kOwItemGoldPick) >= 0 || !OwGenTile(seed, x + i, y + j));
    }
  } else if (k == kCrater) {  // A bowl with six ores, which one can walk down into and back out of.
    int ores = 0;
    for (int i = -3; i <= 3; i++)
      for (int j = -1; j <= 6; j++) ores += OwGenTile(seed, x + i, y + j) == kMatNova;
    CHECK(ores == 6);
    for (int i = -3; i <= 3; i++) CHECK(OwPassable(OwGenTile(seed, x + i, y - 1)));
  } else if (k == kGiant) {
    CHECK(OwGenTile(seed, x - 4, y - 5) == kMatChest && OwDigFrames(kMatIce, 0) > 0 && OwDigFrames(kMatIce, 0) < 60);
  } else if (k == kKite) {
    for (int i = -5; i <= 5; i++) CHECK(OwPassable(OwGenTile(seed, x + i, y - 1)));
    for (int j = 1; j <= 10; j++) CHECK(OwGenTile(seed, x, y - j) == kMatRope);
    CHECK(OwGenTile(seed, x + 2, y - 10) == kMatChest);
  } else if (k == kForge) {
    CHECK(OwGenTile(seed, x - 2, y - 1) == kMatFurnace && OwGenTile(seed, x - 1, y - 1) == kMatAnvil);
    CHECK(OwGenTile(seed, x + 2, y - 1) == kMatChest && OwGenTile(seed, x - 4, y) == kMatLava && OwGenTile(seed, x - 4, y + 1) == kMatStone);
  } else {
    int gems = 0;
    for (int i = -3; i <= 3; i++)
      for (int j = -3; j <= 3; j++) gems += OwGenTile(seed, x + i, y + j) == kMatGem;
    CHECK(gems == 5 && !OwGenTile(seed, x, y));
    CHECK(OwGenTile(seed, x - 3, y) == kMatGold && OwPassable(OwGenTile(seed, x - 4, y)));
  }
}

// A world made before the last four (ticket 287) must not change by one tile: only they may tell the two rules apart.
static void Older(void) {
  static uint8_t old[32][32], now[32][32];
  int none = 0, worlds = 40, missing[kLandmarkKinds] = {0};
  enum { before = kOwSmall | kOwLandmarks | kOwLookouts | kOwTroves | kOwNestAndWreck };
  for (int seed = 1; seed <= worlds; seed++) {
    OwWorldSetRules(before);
    for (int k = kCrater; k < kLandmarkKinds; k++)
      for (int i = -4; i < 4; i++) none += OwLandmarkIn(seed, k, i).kind;
    OwWorldSetRules(kOwRulesNow);
    CHECK(OwWorldWidth(kOwRulesNow) == OwWorldWidth(before) && OwWorldWidth(before) == 4200);
    for (int k = kCrater; k < kLandmarkKinds; k++) {
      int found = 0, pitch = OwLandmarkPitch(k);
      for (int i = OwWorldLeft() / pitch - 1; i <= OwWorldRight() / pitch; i++) found += !!OwLandmarkIn(seed, k, i).kind;
      missing[k] += !found;
    }
    if (seed > 3) continue;
    for (int cx = OwWorldLeft() >> 5; cx <= OwWorldRight() >> 5; cx += 3)
      for (int cy = 2; cy < 16; cy += 3) {
        OwWorldSetRules(before), OwWorldChunk(seed, cx, cy, old);
        OwWorldSetRules(kOwRulesNow), OwWorldChunk(seed, cx, cy, now);
        bool near = false;
        for (int k = kCrater; k < kLandmarkKinds; k++) {
          int pitch = OwLandmarkPitch(k), x = cx * 32;
          OwLandmark a = OwLandmarkIn(seed, k, x / pitch - (x % pitch < 0));
          near |= a.kind && abs(a.x - x - 16) < 48;  // Scattered chests keep 12 columns off them.
        }
        CHECK(near || !memcmp(old, now, sizeof(old)));
      }
  }
  CHECK(!none);
  printf("of %d small worlds, without a crater %d, giant %d, kite %d, forge %d\n", worlds, missing[6], missing[7], missing[8], missing[9]);
}

static void Sites(void) {
  int count[kLandmarkKinds] = {0}, eggs = 0;
  OwWorldSetRules(kOwLarge | kOwLandmarks | kOwLastLandmarks);
  for (int seed = 1; seed <= 200; seed++) {
    OwLandmark sites[64];
    int used = 0;
    uint8_t before[32][32], after[32][32];
    for (int k = 1; k < kLandmarkKinds; k++) {
      int pitch = OwLandmarkPitch(k), last = -10000;
      for (int i = OwWorldLeft() / pitch - 1; i <= OwWorldRight() / pitch; i++) {
        OwLandmark a = OwLandmarkIn(seed, k, i);
        if (!a.kind) continue;
        CHECK(a.kind == k && a.x >= i * pitch && a.x < (i + 1) * pitch && a.x - last >= pitch / 2);
        last = a.x;
        for (int j = 0; j < used; j++) CHECK(abs(a.x - sites[j].x) > 10 || abs(a.y - sites[j].y) > 21);
        sites[used++] = a;
        CheckSite(seed, a);
        if (k == kTower && !count[k]) Reload(seed, a);
        if (k == kElder || k == kCaravan) {
          OwInv inv = {.item = {kOwItemGoldPick}, .count = {1}};
          OwChestTable t = {0};
          OwChest *c = OwChestOpenFor(&t, seed, a.x - (k == kElder ? 3 : 0), a.y + (k == kElder ? -13 : 3), &inv);
          if (k == kElder) eggs += c->item[0] == kYoshiSpottedEgg;
          else CHECK(c->item[0] == kOwItemGoldPick);
        }
        if (k >= kGiant) {
          OwChestTable t = {0};
          OwChest *c = OwChestOpenFor(&t, seed, a.x + (k == kGiant ? -4 : 2), a.y - (k == kGiant ? 5 : k == kKite ? 10 : 1), NULL);
          CHECK(c && c->item[0] == (k == kGiant ? 125 : k == kKite ? 98 : 71));
        }
        if (k == kCamp && !count[k]) {
          int way;
          int pocket = OwDiaryPocket(seed, a.x + 2, a.y - 1, &way);
          CHECK(pocket >= kBiomeIdFloodedMaze && pocket < kBiomeIdCount);
        }
        count[k]++;
      }
    }
    // Regenerate across a chunk edge with cold caches and reverse order.
    if (used && seed <= 10) {
      int cx = sites[0].x >> 5, cy = sites[0].y >> 5;
      OwWorldChunk(seed, cx, cy, before);
      OwWorldForget();
      OwWorldChunk(seed, cx + 1, cy, after);
      OwWorldChunk(seed, cx, cy, after);
      CHECK(!memcmp(before, after, sizeof(before)));
    }
  }
  printf("200 seeds: %d towers, %d camps, %d caravans, %d geodes, %d trees (%d eggs)\n",
         count[1], count[2], count[3], count[4], count[5], eggs);
  printf("           %d craters, %d giants, %d kites, %d forges\n", count[6], count[7], count[8], count[9]);
  for (int k = 1; k < kLandmarkKinds; k++) CHECK(count[k] > 0);
  CHECK(eggs > 0 && eggs < count[kElder]);
}

TEST_MAIN(Legacy(); Older(); Sites())
