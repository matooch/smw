#include "ow_plants.h"
#include "ow_store.h"
#include "ow_village.h"
#include "ow_fort.h"
#include "ow_well.h"
#include "ow_spawn.h"
#include <assert.h>
#include <stdio.h>


int main(void) {
  int seen[kWildCount] = {0}, total = 0, upper = 0, cols = 0;
  OwWorldEdits edits = {0};
  for (int seed = 1; seed <= 100; seed++) {
    int start = (seed % 2 ? -1 : 1) * seed * 3;
    for (int cx = start; cx < start + 4; cx++) {
      cols += kOwChunk;
      for (int cy = 2; cy < 16; cy++) {
        uint8_t a[kOwChunk][kOwChunk];
        OwWorldChunk(seed, cx, cy, a);
        for (int r = 0; r < kOwChunk; r++) {
          for (int c = 0; c < kOwChunk; c++) {
            int tile = a[r][c], x = cx * kOwChunk + c, y = cy * kOwChunk + r;
            if (!OwFoliage(tile)) continue;
            int sx, sy;
            assert(OwPassable(tile) && OwGenTile(seed, x, y) == tile);
            assert(!OwFortAt(seed, x, y, &sx, &sy));
            OwPlant p = OwPlantAt(seed, x, y, tile);
            assert(p < kWildCount);
            seen[p]++;
            int b = OwSpawnBiome(seed, x, y);
            if (b == kOwBiomeDesert) assert(OwPlantDrop(p) == 90);
            if (b == kBiomeIdUpperCaverns && OwPlantDrop(p) == 113) upper++;
            if (p == kWildVine || p == kWildTrail || p == kWildRoots ||
                p == kWildPaleVine || p == kWildIvy || p == kWildWeb) {
              int ceiling = OwGenTile(seed, x, y - 1);
              assert(ceiling == kMatLeaf || OwOneWay(ceiling) || !OwPassable(ceiling));
            }
            if (!total++) {
              OwStoreSet(&edits, x, y, kMatAir);
              assert(OwWorldTile(&edits, seed, x, y) == kMatAir);
              OwStoreSet(&edits, x, y, kMatBrick);
              assert(OwWorldTile(&edits, seed, x, y) == kMatBrick);
              assert(OwStoreSeek(&edits, 0) && OwWorldTile(&edits, seed, x, y) == tile);
            }
          }
        }
      }
    }
  }
  OwStoreFree(&edits);
  for (int i = 0; i < kWildMushroom; i++) assert(seen[i]);
  assert(upper >= cols / 80 && upper <= cols / 45);
  assert(OwPlantDrop(kWildBerry0) == 110 && OwPlantDrop(kWildPuff) == 123);
  assert(OwPlantDrop(kWildFire) == 124 && OwPlantDrop(kWildShell) == 0);
  printf("\n100 seeds, %d plants, %d upper glowcaps in %d columns\n", total, upper, cols);
}
