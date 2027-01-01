#include "test.h"
#include "ow_raid.h"
#include "ow_world.h"

static const int pool[] = {15, 4, 5, 0xab, 0x13, 13, 0x91};
static const int sizes[] = {2, 2, 4, 4, 6, 6, 7, 7};

TEST_MAIN(
  for (int seed = 0; seed < 100; seed++) {
    CHECK(!OwRaidDue(seed, 0, 0));
    CHECK(!OwRaidDue(seed, 0, 1));
  }
  for (int keys = 0; keys <= 7; keys++) {
    CHECK(OwRaidSprite(keys, 0, 0) == (keys < 2 ? 4 : 0x91));
    CHECK(OwRaidCaptainHp(keys) == (keys < 2 ? 5 : 13 + 3 * keys));
    for (int i = 0; i < 42; i++)
      CHECK(OwRaidSprite(keys, 1, i) == pool[i % sizes[keys]]);
  }
  CHECK(OwRaidReward(0, 0) == 30);
  CHECK(OwRaidReward(3, 1) == 85);
  CHECK(OwRaidReward(7, 4) == 175);
  CHECK(OwRaidCount(9, 15) == 12);
  CHECK(OwRaidCount(5, 10) == 6);
  int n = 0;
  for (int day = 0; day < 1000; day++) {
    bool due = OwRaidDue(1234, -320, day);
    CHECK(due == OwRaidDue(1234, -320, day));
    n += due;
  }
  printf("%d raids in 1000 nights\n", n);
  CHECK(n >= 160 && n <= 240);
  OwVillage v = {0};
  v.left = -40;
  v.right = 20;
  v.floor = 120;
  v.count = 3;
  CHECK(OwRaidTarget(&v, -40, 119, kOwStone, kOwBackWall));
  CHECK(!OwRaidTarget(&v, -41, 119, kOwStone, kOwAir));
  CHECK(!OwRaidTarget(&v, 0, 119, kOwPlank, kOwPlank));
  CHECK(!OwRaidTarget(&v, 0, 119, kOwStone, kOwStone));
  CHECK(!OwRaidTarget(&v, 0, 119, kOwAir, kOwPlank));
  CHECK(!OwRaidTarget(&v, 0, 120, kOwDirt, kOwGrass));
  CHECK(OwRaidTarget(&v, 0, 119, kOwDirt, kOwAir));
  OwRaids raids = {0};
  for (int i = 0; i < 8; i++) {
    OwRaid *r = OwRaidFreeSlot(&raids, 3);
    CHECK(r);
    if (r) *r = ((OwRaid){.left = 320 * i, .night = 3, .survivors = 1});
  }
  CHECK(!OwRaidFreeSlot(&raids, 3));
  for (int i = 0; i < 8; i++) CHECK(OwRaidClosed(&raids, 320 * i, 3 * kOwDayFrames));
  CHECK(OwRaidFreeSlot(&raids, 4) == &raids.sites[0]);
  raids.sites[0].night = raids.sites[0].survivors = 1;
  CHECK(OwRaidClosed(&raids, 0, kOwDayFrames));
  CHECK(!OwRaidClosed(&raids, 1, kOwDayFrames));
  CHECK(!OwRaidClosed(&raids, 0, kOwDayFrames + kRaidDusk));
  raids.sites[0].survivors = 0;
  CHECK(!OwRaidClosed(&raids, 0, kOwDayFrames));
)
