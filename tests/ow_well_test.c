#include "ow_well.h"
#include "ow_village.h"
#include "ow_fort.h"
#include "ow_store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  OwBoss bosses[kOwBossSlots] = {0};
  OwRaids raids = {0};
  raids.sites[1] = (OwRaid){.night = 1, .survivors = 1};
  assert(OwWellBlocked(bosses, &raids, kRaidDusk));
  assert(!OwWellBlocked(bosses, &raids, kOwDayFrames));
  raids.sites[1].survivors = 0;
  assert(!OwWellBlocked(bosses, &raids, kRaidDusk));
  bosses[2].kind = kOwBossIggy;
  bosses[2].state = kBossWalk;
  assert(OwWellBlocked(bosses, &raids, 0));
  OwWorldEdits edits = {0};
  int start_x = OwWellInRegion(1, OwSurfaceRegion(1, 16)), floor = OwSurface2(1, start_x);
  assert(OwWellUnbuilt(&edits, start_x, floor));
  for (int i = 0; i <= 2; i++) {
    OwStoreSet(&edits, start_x, floor - i, kMatBrick);
    assert(!OwWellUnbuilt(&edits, start_x, floor));
    OwStoreSet(&edits, start_x, floor - i, kOwNoEdit);
    assert(OwWellUnbuilt(&edits, start_x, floor));
  }
  OwStoreFree(&edits);
  OwWells w = {0};
  assert(!OwWellWake(&w, kWellNone) && !OwWellWake(&w, INT32_MAX));
  for (int i = 0; i < kWellMax; i++) {
    assert(OwWellWake(&w, i));
    assert(!OwWellWake(&w, i));
  }
  assert(!OwWellWake(&w, kWellMax));
  assert(OwPipeAdd(&w, 10, 50) && !OwPipeAdd(&w, 11, 51) && OwPipeAdd(&w, 12, 50) && OwPipeAdd(&w, -9, 300));
  assert(OwPipeAt(&w, 11, 51) == 0 && OwPipeAt(&w, 13, 50) == 1 && OwPipeAt(&w, 11, 52) < 0 && OwPipeAt(&w, 9, 50) < 0);
  OwPipeDrop(&w, 0);
  assert(w.pipes == 2 && OwPipeAt(&w, 10, 50) < 0 && OwPipeAt(&w, 12, 50) == 0 && OwPipeAt(&w, -8, 301) == 1 && !w.pipe[2].y);
  int other = 0, rare = 0;
  for (int seed = 1; seed <= 200; seed++) {
    int start = OwSurfaceRegion(seed, 16);
    for (int r = -6; r <= 6; r++) {
      int x = OwWellInRegion(seed, r);
      assert(x == OwWellInRegion(seed, r));
      if (r == start) assert(x != kWellNone && abs(x - 16) <= 150);
      else if (OwSurfaceBiome(seed, OwRegionStart(seed, r)) == kSurfaceNight)
        assert(x != kWellNone);
      else other++, rare += x != kWellNone;
      int mid = r * 600 + 300;
      OwVillage v = OwVillageAt(seed, mid);
      if (v.count) {
        int gap = OwVillageWell(seed, mid);
        assert(gap > v.houses[1].right && gap < v.houses[2].left);
        assert(OwGenTile(seed, gap, v.floor - 1) == kMatAir);
      }
      if (x == kWellNone) continue;
      assert(OwSurfaceRegion(seed, x) == r && !OwVillageAt(seed, x).count);
      int y = OwSurface2(seed, x), sx, sy;
      assert(!OwPassable(OwGenTile(seed, x, y)));
      for (int j = 0; j <= 2; j++) {
        assert(!OwFortAt(seed, x, y - j, &sx, &sy));
        assert(!OwFortShaft(seed, x, y - j) && !OwFortBeanstalk(seed, x, y - j));
        if (j) assert(OwGenTile(seed, x, y - j) == kMatAir);
      }
    }
  }
  assert(rare * 5 > other && rare * 10 < other * 3);
  printf("star wells: 200 seeds, %d/%d ordinary regions\n", rare, other);
}
