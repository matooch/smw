#include "ow_well.h"
#include "ow_fort.h"
#include "ow_rng.h"
#include "ow_village.h"
#include "ow_store.h"
#include <stdlib.h>
#include <string.h>

bool OwWellUnbuilt(const OwWorldEdits *edits, int x, int floor) {
  uint8_t tile;
  for (int j = 0; j <= 2; j++)
    if (OwStoreFind(edits, x, floor - j, &tile)) return false;
  return true;
}

bool OwWellBlocked(const OwBoss *bosses, const OwRaids *raids, uint32_t clock) {
  for (int i = 0; i < kOwBossSlots; i++)
    if (OwBossFighting(&bosses[i])) return true;
  if (OwIsNight(clock))
    for (int i = 0; i < kRaidSites; i++) {
      const OwRaid *r = &raids->sites[i];
      if (r->night == clock / kOwDayFrames + 1 && r->survivors) return true;
    }
  return false;
}

bool OwWellAwake(const OwWells *w, int x) {
  for (unsigned i = 0; i < w->count; i++)
    if (w->x[i] == x) return true;
  return false;
}

bool OwWellWake(OwWells *w, int x) {
  if (w->count >= kWellMax || x < kOwGen2MinCx * kOwChunk ||
      x >= (kOwGen2MaxCx + 1) * kOwChunk || OwWellAwake(w, x)) return false;
  w->x[w->count++] = x;
  return true;
}

int OwVillageWell(uint64_t seed, int x) {
  int left;
  // The second gap is always present, protected and clear of the grain patch.
  return OwVillageSite(seed, x, &left) ? left + 2 * kOwHousePitch : kWellNone;
}

static int Generate(uint64_t seed, int region) {
  int lo = OwRegionStart(seed, region), hi = OwRegionStart(seed, region + 1);
  uint32_t h = OwHash3(seed + 168, region, 0);
  // Spawn searches up to 63 columns right of column 16. Stay within
  // 150 of both ends of that interval, even beside a region boundary.
  enum { start = 16, minX = start + 63 - 150, endX = start + 151 };
  if (region == OwSurfaceRegion(seed, start)) {
    if (lo < minX) lo = minX;
    if (hi > endX) hi = endX;
  } else if (OwSurfaceBiome(seed, lo) != kSurfaceNight && h % 4) {
    return kWellNone;
  }
  int width = hi - lo;
  if (width <= 0) return kWellNone;
  for (int i = 0; i < width; i++) {
    int x = lo + ((h >> 2) + i) % width;
    if (OwVillageWell(seed, x) != kWellNone || OwShaftNear(seed, x, 2)) continue;
    int f = 0;
    for (; f < OwFortCount(); f++)
      if (abs(OwFortSiteAt(seed, f)->stump - x) <= 10) break;
    if (f < OwFortCount()) continue;
    int y = OwSurface2(seed, x), sx, sy;
    int j = 0;
    for (; j <= 2; j++)
      if (OwFortAt(seed, x, y - j, &sx, &sy) || OwFortShaft(seed, x, y - j) ||
          OwFortBeanstalk(seed, x, y - j)) break;
    if (j <= 2) continue;
    int floor = OwGenTile(seed, x, y);
    if (floor >= kMatGrass && floor <= kMatIce &&
        OwGenTile(seed, x, y - 1) == kMatAir && OwGenTile(seed, x, y - 2) == kMatAir)
      return x;
  }
  return kWellNone;
}

// As with generated chunks, a change to the world's stronghold sites invalidates this cache.
static struct { uint64_t seed; int region, x, valid; } sites[16];

void OwWellForget(void) { memset(sites, 0, sizeof(sites)); }

int OwWellInRegion(uint64_t seed, int region) {
  int i = region & 15;
  if (!sites[i].valid || sites[i].seed != seed || sites[i].region != region) {
    sites[i].x = Generate(seed, region);
    sites[i].seed = seed;
    sites[i].region = region;
    sites[i].valid = 1;
  }
  return sites[i].x;
}
