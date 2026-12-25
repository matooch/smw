#include "test.h"
#include "ow_clock.h"
#include "ow_trade.h"
#include "ow_village.h"
#include <string.h>

static void CheckSites(int seed) {
  int count = 0, horizontal = 0, vertical = 0, sizes = 0;
  OwClaims claims = {0};
  int nearest = 100000, expected = 0;
  for (int x = -50000; x < 50000; x++) {
    OwVillage v = OwOutpostAt(seed, x);
    if (!v.count || x != v.left) continue;
    count++;
    CHECK(v.count >= 1 && v.count <= 3 && v.floor - 7 > 200 && v.floor + 2 < 508);
    sizes |= 1 << v.count;
    int d = v.left > 16 ? v.left - 16 : v.right < 16 ? 16 - v.right : 0;
    if (d < nearest) nearest = d, expected = v.left;
    horizontal += (v.left >> 5) != (v.right >> 5);
    vertical += ((v.floor - 4) >> 5) != ((v.floor + 2) >> 5);
    CHECK(OwCavern(seed, x, v.floor - 4));
    CHECK(!OwVillageAt(seed, v.left).count);
    CHECK(!OwOutpostAt(seed, v.left - 1).count && !OwOutpostAt(seed, v.right + 1).count);
    // Evict the band from the generation cache, then traverse backwards.
    OwOutpostAt(seed + 1, x);
    for (int col = v.right; col >= x; col--) {
      OwVillage again = OwOutpostAt(seed, col);
      CHECK(!memcmp(&again, &v, sizeof v));
      CHECK(!OwCanBuild(&claims, 0, &v, col, v.floor));
      CHECK(!OwPassable(OwGenTile(seed, col, v.floor)));
      CHECK(OwPassable(OwGenTile(seed, col, v.floor - 1)));
      CHECK(OwPassable(OwGenTile(seed, col, v.floor - 2)));
      CHECK(OwGenTile(seed, col, v.floor + 2) == kMatStone);
    }
    CHECK(OwGenTile(seed, x + 1, v.floor - 4) == kMatGem);
    CHECK(!OwCanBuild(&claims, 0, &v, x + 1, v.floor - 4));
    for (int i = 0; i < v.count; i++) {
      OwHouse h = v.houses[i];
      CHECK((OwGenTile(seed, h.right - 3, v.floor - 1) == kMatChest) == (i == 0));
      for (int col = h.left; col <= h.right; col++) {
        CHECK(OwGenTile(seed, col, h.top) == kMatRoof);
        CHECK(OwGenTile(seed, col, v.floor) == kMatPlank);
      }
    }
  }
  printf("seed %d: %d outposts in 100000 columns, %d horizontal and %d vertical crossings\n",
         seed, count, horizontal, vertical);
  CHECK(count >= 29 && count <= 37 && sizes == 14 && horizontal && vertical);
  CHECK(OwNearestOutpost(seed, 16).left == expected);
}

static void Run(void) {
  for (int seed = 1; seed <= 3; seed++) CheckSites(seed);
  OwVillage v = OwNearestOutpost(1, 16);
  OwTown town;
  static OwFolks folks;
  static const OwTowns none;
  for (int tick = 0; tick <= kOwDayFrames; tick += 60) {
    OwNpcStep(&town, &folks, &none, 1, v.right, v.floor - 16, 0, tick, NULL, NULL);
    CHECK(town.count == 1 && town.actors[0].role == kNpcTrader);
    CHECK(town.actors[0].id == kOwCaveTrader);
    CHECK(town.actors[0].state == kNpcWalk || town.actors[0].state == kNpcIdle);
  }
  OwInv inv = {0};
  OwOffers o = OwTradeOffers(1, kOwCaveTrader, &inv, 0, 0);
  CHECK(o.buys == 5 && o.stock[0] == kOwItemTorch);
  for (int i = 1; i < o.buys; i++) CHECK(o.stock[i] == kMatCopper + i - 1);
  OwTalk talk = {kOwCaveTrader, kOwBuy, 0};
  uint32_t coins = 4;
  OwTradeInput(&talk, 1, &inv, &coins, 0, 0, true, 0, (OwMarket){0});
  CHECK(!coins && inv.item[0] == kOwItemTorch && inv.count[0] == 1);
}

TEST_MAIN(Run())
