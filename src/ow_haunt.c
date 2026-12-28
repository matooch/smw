#include "ow_haunt.h"
#include <stdlib.h>
#include "ow_house.h"
#include "ow_rng.h"
#include "ow_town.h"

const OwHaunt *OwHauntHome(const OwHaunts *all, int32_t left, int home) {
  for (int i = 0; i < kHauntMax; i++)
    if (all->rec[i].state && all->rec[i].left == left && all->rec[i].home == home) return &all->rec[i];
  return NULL;
}

const OwHaunt *OwHauntAt(const OwHaunts *all, int x, int y, int rim) {
  for (int i = 0; i < kHauntMax; i++) {
    const OwHaunt *h = &all->rec[i];
    if (h->state == kHauntHaunted && x >= h->x + h->west - rim && x <= h->x + h->east + rim && y >= h->y + h->up - rim && y <= h->y + h->down + rim) return h;
  }
  return NULL;
}

unsigned OwHauntedHomes(const OwHaunts *all, int32_t left) {
  unsigned homes = 0;
  for (int i = 0; i < kHauntMax; i++)
    if (all->rec[i].state == kHauntHaunted && all->rec[i].left == left && all->rec[i].home != kHauntTownHome) homes |= 1u << all->rec[i].home;
  return homes;
}

void OwHauntDrop(OwHaunts *all, int32_t left) {
  for (int i = 0; i < kHauntMax; i++)
    if (all->rec[i].left == left) all->rec[i] = (OwHaunt){0};
}

bool OwHauntBeat(OwHaunt *h, int ghost, unsigned helpers, uint32_t clock) {
  uint32_t night = clock / kOwDayFrames + 1;
  if (h->night != night) h->night = night, h->beaten = h->helpers = 0;
  h->beaten |= 1 << ghost;
  h->helpers |= helpers;
  if (h->beaten != (1 << h->ghosts) - 1) return false;
  h->state = kHauntCleared;
  h->since = clock;
  return true;
}

static OwHaunt *Add(OwHaunts *all, OwHaunt h) {
  for (int i = 0; i < kHauntMax; i++)
    if (!all->rec[i].state) {
      all->rec[i] = h;
      return &all->rec[i];
    }
  return NULL;  // The houses that don't fit stay as they are.
}

static void Haunt(OwHaunt *h, uint64_t seed) {
  h->state = kHauntHaunted;
  h->ghosts = 2 + (OwHash3(seed + 881 + h->since, h->x, h->y) & 1);
}

static bool Unlucky(uint64_t seed, int x, int y, uint32_t since, int chance) {
  return OwHash3(seed + 880 + since, x, y) % 100 < (uint32_t)chance;
}

static void Measure(OwHaunt *h, const OwRoom *room) {
  h->x = room->bed_x, h->y = room->bed_y;
  h->west = room->left - h->x, h->east = room->right - h->x, h->up = room->top - h->y, h->down = room->bottom - h->y;
}

// A resident lives there, or a player sleeps there.
static bool Used(const OwTowns *t, int i, const OwFolks *f, const OwWorldEdits *edits, const OwBeds *beds, uint64_t seed, int x, int y) {
  const OwTownSite *s = &t->site[i];
  for (int h = 0; h < kTownHomes; h++) {
    if (s->home[h].state != kHomeLived || s->home[h].bed_x != x || s->home[h].bed_y != y) continue;
    const OwFolk *a = OwFolkFind(f, s->x - kTownReach, h);
    if (!a || !a->died) return true;
  }
  return OwPlayersHouse(edits, seed, beds, x, y);
}

static OwHaunt *FindBed(OwHaunts *all, int32_t left, int x, int y) {
  for (int i = 0; i < kHauntMax; i++)
    if (all->rec[i].state && all->rec[i].left == left && all->rec[i].x == x && all->rec[i].y == y) return &all->rec[i];
  return NULL;
}

// Not for houses outside villages, nor for the caverns' huts.
static bool VillageHome(uint64_t seed, int32_t left, int home, const OwClaims *claims, const OwBeds *beds, OwHaunt *out) {
  OwVillage v = OwVillageAt(seed, left);
  if (v.left != left || home >= v.count) return false;
  OwHouse h = v.houses[home];
  for (int p = 0; p < kOwPlayers; p++) {
    if (claims->house[p] == home + 1 && claims->left[p] == left) return false;
    if (beds->valid[p] && beds->x[p] >= h.left && beds->x[p] <= h.right && beds->y[p] > h.top && beds->y[p] <= v.floor) return false;
  }
  *out = (OwHaunt){.left = left, .home = home};
  OwRoom room = {h.left + 1, h.right - 1, h.top + 1, v.floor - 1, h.left + 1, v.floor - 1};  // As they were built (HouseTile).
  Measure(out, &room);
  return true;
}

void OwHauntMorning(OwTowns *t, const OwFolks *f, const OwWorldEdits *edits, const OwClaims *claims, const OwBeds *beds, uint64_t seed,
                    uint32_t day, int chance) {
  OwHaunts *all = &t->haunts;
  uint32_t last = all->day;
  all->day = day;
  for (int i = 0; i < kHauntMax; i++) {
    OwHaunt *h = &all->rec[i];
    if (!h->state) continue;
    if (h->home != kHauntTownHome) {
      if (h->state == kHauntCleared) *h = (OwHaunt){0};
      continue;
    }
    int town = OwTownOf(t, h->left);
    OwRoom room = {0};
    int needs = town < 0 ? kHouseBed : OwHouseCheck(edits, seed, h->x, h->y, &room);  // Its first bed may be another one by now.
    if (h->state == kHauntCleared) h->state = kHauntSafe;
    if (needs != kHouseBed && (room.bed_x != h->x || room.bed_y != h->y) && FindBed(all, h->left, room.bed_x, room.bed_y)) needs = kHouseBed;
    if (needs == kHouseBed || Used(t, town, f, edits, beds, seed, room.bed_x, room.bed_y) || (needs && h->state == kHauntEmpty)) {
      *h = (OwHaunt){0};
      continue;
    }
    if (needs) continue;  // A hole in the wall drives nobody out.
    Measure(h, &room);
    if (h->state != kHauntEmpty || day - h->since < kHauntNights) continue;
    if (Unlucky(seed, h->x, h->y, h->since, chance)) Haunt(h, seed);
    else h->state = kHauntSafe;
  }
  for (uint32_t i = 0; i < t->count; i++) {
    OwTownBed houses[kTownBeds];
    int32_t left = t->site[i].x - kTownReach;
    for (int k = 0, n = OwTownHouses(edits, seed, &t->site[i], houses); k < n; k++)
      if (!houses[k].needs && !FindBed(all, left, houses[k].x, houses[k].y) && !Used(t, i, f, edits, beds, seed, houses[k].x, houses[k].y))
        Add(all, (OwHaunt){.left = left, .x = houses[k].x, .y = houses[k].y, .since = day - 1, .home = kHauntTownHome, .state = kHauntEmpty});
  }
  for (int i = 0; i < kFolkMax; i++) {
    const OwFolk *a = &f->rec[i];
    if (!a->used || !a->died) continue;
    uint32_t since = (a->died - 1) / kOwDayFrames;
    OwHaunt h;
    if (since + kHauntNights <= last || since + kHauntNights > day || OwTownOf(t, a->left) >= 0 || OwHauntHome(all, a->left, a->home) ||
        !VillageHome(seed, a->left, a->home, claims, beds, &h) || !Unlucky(seed, h.x, h.y, since, chance)) continue;
    h.since = since;
    Haunt(&h, seed);
    Add(all, h);
  }
}

bool OwHauntNow(OwTowns *t, OwFolks *f, const OwWorldEdits *edits, const OwClaims *claims, const OwBeds *beds, uint64_t seed, int x, uint32_t clock) {
  int i = OwTownAt(t, x);
  OwHaunt best = {0}, h;
  if (i >= 0) {
    OwTownBed houses[kTownBeds];
    int32_t left = t->site[i].x - kTownReach;
    for (int k = 0, n = OwTownHouses(edits, seed, &t->site[i], houses); k < n; k++) {
      OwRoom room;
      if (houses[k].needs || (best.home && abs(houses[k].x - x) >= abs(best.x - x)) || Used(t, i, f, edits, beds, seed, houses[k].x, houses[k].y)) continue;
      OwHouseCheck(edits, seed, houses[k].x, houses[k].y, &room);
      best = (OwHaunt){.left = left, .home = kHauntTownHome};
      Measure(&best, &room);
    }
    if (!best.home) return false;
    OwHaunt *old = FindBed(&t->haunts, left, best.x, best.y);
    if (old) *old = (OwHaunt){0};
  } else {
    OwVillage v = OwVillageAt(seed, x);
    bool found = false;
    for (int home = 0; home < v.count && home < 5; home++)
      if (VillageHome(seed, v.left, home, claims, beds, &h) && !OwHauntHome(&t->haunts, v.left, home) && (!found || abs(h.x - x) < abs(best.x - x)))
        best = h, found = true;
    OwFolk *a = found ? OwFolkGet(f, v.left, best.home) : NULL;
    if (!a) return false;
    if (!a->died) a->died = clock + 1;
  }
  best.since = clock / kOwDayFrames;
  Haunt(&best, seed);
  return Add(&t->haunts, best) != NULL;
}
