#include "test.h"
#include "ow_world.h"
#include "ow_village.h"
#include "ow_fort.h"
#include <stdlib.h>

static void CheckWorld(uint64_t seed, int rules, int width) {
  OwWorldSetRules(rules);
  int left = OwWorldLeft(), right = OwWorldRight();
  CHECK(right - left + 1 == width && kOwWorldRows == 512);
  CHECK(OwInWorld(left) && OwInWorld(right) && !OwInWorld(left - 1) && !OwInWorld(right + 1));
  CHECK(OwVillageAt(seed, kOwWorldCenter).count);
  uint16_t places[kFortMax] = {0};
  OwFortSetPlaces(places);
  for (int f = 0; f < OwFortCount(); f++) {
    places[f] = OwFortChoose(seed, f, NULL, true);
    OwFortSetPlaces(places);
    const OwFortSite *s = OwFortSiteAt(seed, f);
    const OwFortDef *d = OwFortDefAt(f);
    CHECK(s->x - kFortApron >= left && s->x + d->w - 1 <= right);
    CHECK(s->y >= 0 && s->y + d->h <= kOwWorldRows);
    if (f == 3) CHECK(OwSurfaceBiome(seed, s->x) == kSurfaceSky);
    for (int j = 0; j < f; j++) {
      const OwFortSite *other = OwFortSiteAt(seed, j);
      const OwFortDef *prev = OwFortDefAt(j);
      CHECK(s->x + d->w <= other->x - kFortApron || other->x + prev->w <= s->x - kFortApron ||
            s->y + d->h <= other->y || other->y + prev->h <= s->y);
    }
  }
  if (seed < 3) {
    OwWorldForget();
    for (int row = 0; row < kOwWorldRows; row++) {
      CHECK(OwGenTile(seed, left - 1, row) == kMatBedrock);
      CHECK(OwGenTile(seed, right + 1, row) == kMatBedrock);
    }
    CHECK(OwGenTile(seed, left, 0) == kMatAir && OwGenTile(seed, right, 0) == kMatAir);
  }
}

static void CheckTerrainCache(void) {
  OwWorldForget();
  uint8_t tiles[kOwChunk][kOwChunk] = {{0}};
  unsigned before = OwGeneratedChunks();
  for (int i = 0; i < 2048; i++) {
    tiles[0][0] = i & 255;
    OwCacheChunk(7, i, 0, tiles);
    CHECK(OwGenTile(7, i * kOwChunk, 0) == (i & 255));
    CHECK(!OwChunkCached(8, i, 0));
  }
  CHECK(!OwChunkCached(7, 0, 0) && OwGeneratedChunks() == before);
  OwWorldForget();
  CHECK(!OwChunkCached(7, 2047, 0));
  uint8_t window[kOwWindowH][kOwWindowW];
  int rows[] = {-5, 117, kOwWorldRows - 7};
  for (int i = 0; i < 3; i++) {
    OwGenWindowAt(7, -39, rows[i], window);
    for (int y = 0; y < kOwWindowH; y++)
      for (int x = 0; x < kOwWindowW; x++)
        CHECK(window[y][x] == OwGenTile(7, x - 39, rows[i] + y));
  }
}

int main(void) {
  for (int i = 0; i < 50; i++) {
    CheckWorld(i, kOwSmall, 4200);
    CheckWorld(i, kOwMedium, 6400);
    CheckWorld(i, kOwLarge, 8400);
  }
  OwWorldSetRules(1);
  CheckTerrainCache();
  CHECK(OwInWorld(-500000) && OwInWorld(500000));
  CHECK(OwGenTile(49, 500000, 0) == kMatAir);
  if (g_fail) return 1;
  puts("ok");
  return 0;
}
