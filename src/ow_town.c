#include "ow_town.h"
#include <stdlib.h>
#include <string.h>
#include "ow_fort.h"
#include "ow_house.h"
#include "ow_village.h"

int OwTownAt(const OwTowns *t, int x) {
  for (uint32_t i = 0; i < t->count; i++)
    if (abs(x - t->site[i].x) <= kTownReach) return i;
  return -1;
}

const char *OwTownRefusal(const OwTowns *t, uint64_t seed, int x, int y) {
  int sx, sy, surface = OwSurface2(seed, x);
  if (OwFortAt(seed, x, y, &sx, &sy)) return "Not in a stronghold.";
  if (y > surface + 8) return "A town lies on the surface.";
  for (int d = -kTownReach; d <= kTownReach; d += 24)  // The shortest village is 41 wide.
    if (OwVillageAt(seed, x + d).count) return "Too close to a village.";
  if (t->count == kTownMax) return "The world has eight towns.";
  for (uint32_t i = 0; i < t->count; i++)
    if (abs(x - t->site[i].x) <= 2 * kTownReach) return "Too close to a town.";
  return NULL;
}

bool OwTownAdd(OwTowns *t, int x, int y, int founder) {
  if (t->count == kTownMax) return false;
  for (uint32_t i = 0; i < t->count; i++)
    if (llabs((long long)x - t->site[i].x) <= 2 * kTownReach) return false;
  t->site[t->count++] = (OwTownSite){x, y, founder};
  return true;
}

void OwTownDrop(OwTowns *t, int i) {
  memmove(&t->site[i], &t->site[i + 1], (--t->count - i) * sizeof(*t->site));
  t->site[t->count] = (OwTownSite){0};
}

int OwTownHouses(const OwWorldEdits *edits, uint64_t seed, const OwTownSite *site, OwTownBed out[kTownBeds]) {
  int n = 0;
  for (int x = site->x - kTownReach; x <= site->x + kTownReach && n < kTownBeds; x++)
    for (int y = site->y - 24; y <= site->y + 24 && n < kTownBeds; y++) {
      if (OwWorldTile(edits, seed, x, y) != kOwBed) continue;
      OwRoom room;
      int needs = OwHouseCheck(edits, seed, x, y, &room);
      if (room.bed_x == x && room.bed_y == y) out[n++] = (OwTownBed){x, y, needs};  // One house, however many beds.
    }
  return n;
}
