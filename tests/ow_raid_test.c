#include "test.h"
#include "ow_raid.h"
#include "ow_world.h"

TEST_MAIN(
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
  raids.sites[0].night = raids.sites[0].survivors = 1;
  CHECK(OwRaidClosed(&raids, 0, kOwDayFrames));
  CHECK(!OwRaidClosed(&raids, 1, kOwDayFrames));
  CHECK(!OwRaidClosed(&raids, 0, kOwDayFrames + kRaidDusk));
  raids.sites[0].survivors = 0;
  CHECK(!OwRaidClosed(&raids, 0, kOwDayFrames));
)
