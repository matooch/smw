#include "test.h"
#include "ow_trove.h"
#include "ow_chasm.h"
#include "ow_egg.h"
#include "ow_fort.h"
#include "ow_items.h"
#include "ow_landmark.h"
#include "ow_plants.h"
#include "ow_save.h"
#include "ow_scene.h"
#include "ow_spawn.h"
#include "ow_well.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

// 130 columns of chunks under rules 0 to 4 and with landmarks, captured on 052b3db: what older worlds are made of.
static void Legacy(void) {
  static const int rules[] = {0, 1, 2, 3, 4, 18};
  static const uint32_t expected[] = {0xe62e341b, 0xa775bc8b, 0x8ca36c83, 0x4b69a0e2, 0xc15a1937, 0x5b283949};
  for (int k = 0; k < 6; k++) {
    OwWorldSetRules(rules[k]);
    uint32_t h = 2166136261u;
    for (int x = -55; x < 75; x++)
      for (int y = 0; y < 16; y++) {
        uint8_t a[32][32];
        OwWorldChunk(k + 1, x, y, a);
        for (int i = 0; i < 1024; i++) h = (h ^ a[i / 32][i % 32]) * 16777619u;
      }
    printf("rules %d: %08x\n", rules[k], h);
    CHECK(h == expected[k]);
  }
}

static int T(uint64_t seed, int x, int y) { return OwGenTile(seed, x, y); }
static bool Stand(uint64_t seed, int x, int y) {
  return (!OwPassable(T(seed, x, y + 1)) || OwOneWay(T(seed, x, y + 1))) && OwPassable(T(seed, x, y)) && OwPassable(T(seed, x, y - 1));
}

static void CheckChest(uint64_t seed, int x, int y, bool *behind) {
  int ex, ey, sx, sy, u, v;
  bool deep = y > OwSurface2(seed, x);
  CHECK(OwInWorld(x - 4) && OwInWorld(x + 4));
  if (y < 224) CHECK(!OwChasmOpen(seed, x) && !OwVillageAt(seed, x - 6).count && !OwVillageAt(seed, x + 6).count);
  CHECK(Stand(seed, x, y));  // Floor below and air above: nothing floats.
  CHECK(!OwFortAt(seed, x, y, &sx, &sy) && !OwFortHouseAt(seed, x, y, &sx, &sy));
  CHECK(!deep || (!OwOutpostAt(seed, x).count && OwPocketOrigin(seed, x, y, &u, &v) == kBiomeIdCount && OwDeepBiomeAt(seed, x, y, &u) == kBiomeIdCount));
  int well = OwWellInRegion(seed, OwSurfaceRegion(seed, x));
  CHECK(!OwLandmarkAt(seed, x, y, kMatChest).kind && (deep || well < x - 4 || well > x + 4));
  CHECK(!OwEggChest(seed, &ex, &ey) || ex != x || ey != y);
  for (int j = -3; j <= 2; j++)
    for (int i = -4; i <= 4; i++) CHECK(!OwLiquid(T(seed, x + i, y + j)));
  *behind = false;
  if (Stand(seed, x - 1, y) || Stand(seed, x + 1, y)) {
    // Closed on both sides with the cave one block on: behind a wall.
    for (int s = -1; s <= 1; s += 2)
      *behind |= deep && Stand(seed, x + s, y) && !OwPassable(T(seed, x + 2 * s, y)) && !OwPassable(T(seed, x - s, y)) &&
                 !OwPassable(T(seed, x, y - 2)) && !OwPassable(T(seed, x + s, y - 2)) && Stand(seed, x + 3 * s, y);
    if (*behind) for (int s = -2; s <= 2; s++) CHECK(OwPassable(T(seed, x + s, y)) || OwDigFrames(T(seed, x + s, y), 0) > 0);
  } else CHECK(!deep);
  // On the surface, whatever it stands on can be climbed from the ground or the shape below it, a few rows at a time.
  if (!deep) CHECK(OwSurface2(seed, x) - y <= 24);
}

static void Sites(void) {
  for (int size = kOwSmall; size <= kOwLarge; size += 2) {
    const char *many = getenv("OW_SEEDS");  // 200 for the full count, 7 minutes.
    int seeds = many ? atoi(many) : 3, up = 0, mid = 0, low = 0, hidden = 0, most = 0, caves = 0, looks[4] = {0};
    if (size == kOwLarge) seeds = (seeds + 4) / 5;
    int plants[3] = {0}, cols[3] = {0}, moss = 0;
    OwWorldSetRules(size | kOwLandmarks | kOwTroves);
    for (int seed = 1; seed <= seeds; seed++) {
      int n = 0;
      static uint8_t a[32][32];
      for (int cx = OwWorldLeft() >> 5; cx <= OwWorldRight() >> 5; cx++) {
        int surf[32];
        for (int i = 0; i < 32; i++) surf[i] = OwSurface2(seed, cx * 32 + i);
        for (int cy = 2; cy < 14; cy++) {
          OwWorldChunk(seed, cx, cy, a);
          for (int i = 0; i < 1024; i++) {
            int x = cx * 32 + i % 32, y = cy * 32 + i / 32, t = a[i / 32][i % 32];
            bool deep = y > surf[i % 32];
            caves += deep && t == kMatAir;
            if (OwFoliage(t) && size == kOwSmall) {
              OwPlant p = OwPlantAt(seed, x, y, t);
              if (p >= kWildMushroom) {
                int b = OwSpawnBiome(seed, x, y);
                CHECK(p == kWildMushroom ? OwPlantDrop(p) == kOwItemMushroom && (b == kBiomeIdForest || b == kBiomeIdUpperCaverns || b == kBiomeIdDeepCaverns) :
                      p == kWildFlower ? OwPlantDrop(p) == kOwItemFlower && b == kOwBiomeDesert : OwPlantDrop(p) == kOwItemIceFlower && b == kOwBiomeSnow);
                OwChamber room;  // A chamber may have dug the ground away under any plant.
                bool dug = OwChamberIn(seed, x / kOwChamberRegion - (x < 0), &room) && OwChamberTile(&room, seed, x, y + 1) >= 0;
                CHECK(dug || !OwPassable(T(seed, x, y + 1)) || OwOneWay(T(seed, x, y + 1)));
                if (deep) moss++; else plants[p - kWildMushroom]++;
              }
            }
            if (t != kMatChest || !OwTroveAt(seed, x, y)) continue;
            bool behind;
            CheckChest(seed, x, y, &behind);
            n++, hidden += behind;
            if (!deep) {
              int floor = T(seed, x, y + 1);
              up++, looks[OwHillTop(floor) ? 0 : OwOneWay(floor) ? 1 : T(seed, x - 1, y) == kMatWood || T(seed, x + 1, y) == kMatWood || T(seed, x - 2, y) == kMatWood || T(seed, x + 2, y) == kMatWood ? 2 : 3]++;
            } else if (y < 256) mid++; else low++;
          }
        }
      }
      for (int x = OwWorldLeft(); x <= OwWorldRight() && size == kOwSmall; x++) {
        OwStyle s = OwStyleOf(seed, x);
        if (s == kStyleForest) cols[0]++; else if (s == kStyleDesert) cols[1]++; else if (s == kStyleSnow) cols[2]++;
      }
      if (n > most) most = n;
    }
    int width = OwWorldWidth(OwWorldRules()) * seeds;
    printf("size %d, %d seeds: %d on the surface (1 in %d columns; hilltop %d, branch or cap %d, tree %d, ground %d), %d above row 256 and %d below (1 in %lld and %lld cells, %d cave cells each), %d behind a wall, at most %d in a world\n",
           size, seeds, up, width / up, looks[0], looks[1], looks[2], looks[3], mid, low, (long long)width * 128 / mid, (long long)width * 192 / low, caves / (mid + low), hidden, most);
    if (size == kOwSmall) {
      printf("mushrooms: 1 in %d forest columns, %d a world in caves; fire flower 1 in %d desert, ice flower 1 in %d snow columns\n",
             cols[0] / (plants[0] + !plants[0]), moss / seeds, cols[1] / (plants[1] + !plants[1]), cols[2] / (plants[2] + !plants[2]));
      CHECK(most <= kChestMax - kTroveSpare);  // The usual size cannot fill the table with these alone.
    }
    CHECK(width / up >= 150 && width / up <= 250 && hidden * 20 > mid + low);
  }
}

static void Order(void) {
  OwWorldSetRules(kOwRulesNow);
  for (int seed = 1; seed <= 2; seed++)
    for (int cx = -40; cx < 40; cx += 3)
      for (int cy = 2; cy < 14; cy++) {
        uint8_t a[32][32], b[32][32];
        OwWorldChunk(seed, cx, cy, a);
        OwWorldForget();
        OwWorldChunk(seed, cx + 1, cy, b);
        OwWorldChunk(seed + 1, cx, cy, b);
        OwWorldChunk(seed, cx, cy, b);
        CHECK(!memcmp(a, b, sizeof(a)));
      }
}

static void Loot(void) {
  enum { n = 2500 };
  OwWorldSetRules(kOwRulesNow);
  printf("%-14s%8s%8s%8s%8s\n", "in % of chests", "tier 0", "tier 1", "tier 2", "tier 3");
  static int got[4][256], sum[4][256];
  int made[4] = {0};
  for (int i = 0; made[0] < n || made[1] < n || made[2] < n || made[3] < n; i++) {
    int x = OwWorldLeft() + i * 37 % OwWorldWidth(OwWorldRules()), y = 100 + i * 13 % 340, t = OwTroveTier(7, x, y);
    if (made[t] == n) continue;
    made[t]++;
    OwChest c = OwTroveLoot(7, x, y);
    for (int k = 0; k < kChestSlots; k++) {
      if (!c.count[k]) { CHECK(k >= 3 || c.item[k]); continue; }
      CHECK(c.item[k] == kChestCoins || c.count[k] <= OwItem(c.item[k])->max_stack);
      for (int j = 0; j < k; j++) CHECK(c.item[j] != c.item[k]);
      got[t][c.item[k]]++, sum[t][c.item[k]] += c.count[k];
    }
  }
  for (int id = 1; id < 256; id++) {
    if (!(got[0][id] | got[1][id] | got[2][id] | got[3][id])) continue;
    printf("%-14s", id == kChestCoins ? "COINS" : OwItem(id)->name);
    for (int t = 0; t < 4; t++) got[t][id] ? printf("%5.1f x%-2.0f", 100.0 * got[t][id] / n, (double)sum[t][id] / got[t][id]) : printf("%8s", "-");
    puts("");
  }
  int rare[4], mush = 0;
  for (int t = 0; t < 4; t++) rare[t] = got[t][kOwItemCape] + got[t][kOwItemFlower] + got[t][kOwItemIceFlower], mush += got[t][kOwItemMushroom];
  CHECK(mush > 4 * n / 7 && mush < 4 * n / 5 && rare[0] > n / 40 && rare[0] < n / 22 && rare[3] > rare[0] * 2);
}

// An emptied chest stays empty after a load; a nearly full table turns the scattered chests away, and breaking one still pays.
static void Keep(void) {
  static OwSaveData in, out;
  static OwChests s;
  static uint8_t data[kOwWorldFileMax];
  OwWorldSetRules(kOwRulesNow);
  int x = 0, y = 0;
  for (int i = 0; !y; i++)
    for (int j = 130; j < 440 && !y; j++)
      if (OwGenTile(3, i, j) == kMatChest && OwTroveAt(3, i, j)) x = i, y = j;
  in.seed = 3, in.rules = kOwRulesNow, in.window_y0 = 105;
  OwChest *c = OwChestOpen(&in.chests, 3, x, y), want = OwTroveLoot(3, x, y);
  CHECK(c && !memcmp(c, &want, sizeof(want)) && c->count[0]);
  uint32_t coins = 0;
  for (int i = 0; i < kChestSlots; i++) OwChestMove(c, &in.inv[0], &coins, 0, i);
  size_t n = OwSaveSerialise(&in, data, sizeof(data));
  CHECK(n && !OwSaveParse(data, n, 3, &out) && out.rules == kOwRulesNow && out.chests.used == 1);
  c = OwChestOpen(&out.chests, 3, x, y);
  for (int i = 0; i < kChestSlots; i++) CHECK(!c->count[i]);
  OwSaveFree(&out);
  for (int i = 0; i < kChestMax - kTroveSpare; i++) CHECK(OwChestPlace(&s.table, i, 1));
  OwInv inv = {0};
  coins = 0;
  CHECK(!OwChestOpen(&s.table, 3, x, y) && OwChestPlace(&s.table, -1, 1));
  OwChestMine(&s, &inv, &coins, 3, x, y);
  CHECK((inv.count[0] || coins) && s.table.used == kChestMax - kTroveSpare + 1);
}

static void Speed(void) {
  uint8_t a[32][32];
  double ms[2];
  for (int pass = 0; pass < 2; pass++) {
    OwWorldSetRules(kOwSmall | kOwLandmarks | (pass ? kOwTroves : 0));
    clock_t t = clock();
    for (int seed = 1; seed <= 2; seed++)
      for (int cx = -50; cx < 70; cx++)
        for (int cy = 2; cy < 14; cy++) OwWorldChunk(seed, cx, cy, a);
    ms[pass] = 1000.0 * (clock() - t) / CLOCKS_PER_SEC / (2 * 120 * 12);
  }
  printf("a chunk: %.4f ms, with chests %.4f ms\n", ms[0], ms[1]);  // Not checked: the machine may be busy.
}

TEST_MAIN(Legacy(); Sites(); Order(); Loot(); Keep(); Speed())
