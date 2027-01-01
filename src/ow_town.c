#include "ow_town.h"
#include <stdlib.h>
#include <string.h>
#include "ow_fort.h"
#include "ow_house.h"
#include "ow_rng.h"

int OwTownAt(const OwTowns *t, int x) {
  for (uint32_t i = 0; i < t->count; i++)
    if (abs(x - t->site[i].x) <= kTownReach) return i;
  return -1;
}

int OwTownOf(const OwTowns *t, int32_t left) {
  for (uint32_t i = 0; i < t->count; i++)
    if (t->site[i].x - kTownReach == left) return i;
  return -1;
}

OwVillage OwSettlementAt(const OwTowns *t, uint64_t seed, int x) {
  int i = OwTownAt(t, x);
  if (i < 0) return OwVillageAt(seed, x);
  const OwTownSite *s = &t->site[i];
  OwVillage v = {.left = s->x - kTownReach, .right = s->x + kTownReach, .floor = s->y + 1};
  for (int h = 0; h < kTownHomes; h++) v.count += s->home[h].state == kHomeLived;
  return v;
}

uint32_t OwWhoLives(const OwTowns *t, uint64_t seed, int32_t left, int home, int count, int gen, OwPersona *who) {
  int i = OwTownOf(t, left);
  if (i >= 0) {
    const OwResident *r = &t->site[i].home[home];
    left = r->from, home = r->home, count = r->count, gen = r->gen;
  }
  *who = OwPersonaOf(seed, left, home, count, gen);
  return OwHash3(seed + 111, left, home + 8 * gen);
}

const char *OwTownRefusal(const OwTowns *t, uint64_t seed, int x, int y) {
  int sx, sy, surface = OwSurface2(seed, x);
  if (OwFortAt(seed, x, y, &sx, &sy)) return "Not in a stronghold.";
  if (y > surface + 8) return "A town lies on the surface.";
  int lot = OwFortHouseNear(seed, x, kTownReach);
  if (lot) return lot > kFortLookout ? "Too close to a side stronghold." : "Too close to a ghost house.";
  for (int d = -kTownReach - kTownGap; d <= kTownReach + kTownGap; d += 24)  // The shortest village is 41 wide.
    if (OwVillageAt(seed, x + d).count) return "Too close to a village.";
  if (t->count == kTownMax) return "The world has eight towns.";
  for (uint32_t i = 0; i < t->count; i++)
    if (abs(x - t->site[i].x) <= 2 * kTownReach + kTownGap) return "Too close to a town.";
  return NULL;
}

bool OwTownAdd(OwTowns *t, int x, int y, int founder) {
  if (t->count == kTownMax) return false;
  for (uint32_t i = 0; i < t->count; i++)
    if (llabs((long long)x - t->site[i].x) <= 2 * kTownReach) return false;
  t->site[t->count++] = (OwTownSite){.x = x, .y = y, .founder = founder, .level = 1};
  return true;
}

static void Forget(OwFolks *f, int32_t left, int home) {
  OwFolk *a = OwFolkFind(f, left, home);
  if (a) *a = (OwFolk){0};
}

void OwTownDrop(OwTowns *t, int i, OwFolks *f) {
  for (int h = 0; h < kTownHomes; h++) Forget(f, t->site[i].x - kTownReach, h);
  OwHauntDrop(&t->haunts, t->site[i].x - kTownReach);
  memmove(&t->site[i], &t->site[i + 1], (--t->count - i) * sizeof(*t->site));
  t->site[t->count] = (OwTownSite){0};
}

int OwTownHouses(const OwWorldEdits *edits, uint64_t seed, const OwTownSite *site, OwTownBed out[kTownBeds]) {
  int n = 0;
  for (int x = site->x - kTownReach; x <= site->x + kTownReach && n < kTownBeds; x++)
    for (int y = site->y - 24; y <= site->y + 24 && n < kTownBeds; y++) {
      uint8_t tile;
      if (!OwStoreFind(edits, x, y, &tile) || tile != kOwBed) continue;  // Nature has no beds.
      OwRoom room;
      int needs = OwHouseCheck(edits, seed, x, y, &room);
      if (room.bed_x == x && room.bed_y == y) out[n++] = (OwTownBed){x, y, needs};  // One house, however many beds.
    }
  return n;
}

bool OwPlayersHouse(const OwWorldEdits *edits, uint64_t seed, const OwBeds *beds, int x, int y) {
  for (int p = 0; p < kOwPlayers; p++) {
    OwRoom room;
    if (!beds->valid[p] || abs(beds->x[p] - x) > kHouseMaxW || abs(beds->y[p] - y) > kHouseMaxH) continue;
    OwHouseCheck(edits, seed, beds->x[p], beds->y[p] - 1, &room);  // They keep the floor under the bed.
    if (room.bed_x == x && room.bed_y == y) return true;
  }
  return false;
}

static bool Taken(const OwTownSite *s, int but, int x, int y) {
  for (int h = 0; h < kTownHomes; h++)
    if (h != but && s->home[h].state == kHomeLived && s->home[h].bed_x == x && s->home[h].bed_y == y) return true;
  return false;
}

static bool Stands(const OwWorldEdits *edits, uint64_t seed, int x, int floor) {
  int t = OwWorldTile(edits, seed, x, floor), feet = OwWorldTile(edits, seed, x, floor - 1);
  int head = OwWorldTile(edits, seed, x, floor - 2);
  return (!OwPassable(t) || OwOneWay(t)) && (OwPassable(feet) || OwDoor(feet)) && !OwLiquid(feet) && (OwPassable(head) || OwDoor(head));  // They have the key.
}

void OwTownWalk(const OwWorldEdits *edits, uint64_t seed, OwResident *r) {
  r->west = r->east = 0;
  while (r->west > -kTownWalk && Stands(edits, seed, r->door_x + r->west - 1, r->floor)) r->west--;
  while (r->east < kTownWalk && Stands(edits, seed, r->door_x + r->east + 1, r->floor)) r->east++;
}

static int Check(const OwWorldEdits *edits, uint64_t seed, OwResident *r, int x, int y) {
  OwRoom room;
  int needs = OwHouseCheck(edits, seed, x, y, &room);
  if (needs) return needs;
  r->bed_x = room.bed_x, r->bed_y = room.bed_y, r->door_x = room.door_x, r->floor = room.floor;
  OwTownWalk(edits, seed, r);
  return kHouseGood;
}

// A friend brings along what they feel. Someone new takes over the old house at once: nobody died there.
static void Move(OwFolks *f, OwFolk *old, int32_t left, int home) {
  OwFolk was = *old;
  *old = (OwFolk){.left = was.left, .home = was.home, .used = 1, .gen = was.gen + 1, .away = was.away + (was.away < 15)};
  OwFolk *a = OwFolkGet(f, left, home);
  if (!a) return;
  *a = (OwFolk){.left = left, .home = home, .used = 1, .day = was.day, .hurt = was.hurt, .wound = was.wound, .grudge = was.grudge};
  memcpy(a->points, was.points, sizeof(a->points));
  memcpy(a->did, was.did, sizeof(a->did));
  memcpy(a->tier, was.tier, sizeof(a->tier));
}

static void Arrive(OwTownSite *s, OwFolks *f, const OwHaunts *haunts, const OwWorldEdits *edits, const OwBeds *beds, uint64_t seed) {
  int32_t left = s->x - kTownReach;
  int to = -1;
  for (int h = kTownHomes - 1; h >= 0; h--) {
    OwResident *r = &s->home[h];
    if (r->state == kHomeAsked) {
      const OwFolk *old = OwFolkFind(f, r->from, r->home);
      if (!old || old->died || old->gen != r->gen) *r = (OwResident){0};  // Never got to pack.
    }
    if (r->state == kHomeAsked || (r->state == kHomeEmpty && (to < 0 || s->home[to].state == kHomeEmpty))) to = h;
  }
  if (to < 0) return;
  OwTownBed houses[kTownBeds];
  int k = 0, n = OwTownHouses(edits, seed, s, houses);
  while (k < n && (houses[k].needs || Taken(s, -1, houses[k].x, houses[k].y) || OwPlayersHouse(edits, seed, beds, houses[k].x, houses[k].y) ||
                   OwHauntAt(haunts, houses[k].x, houses[k].y, 0))) k++;
  if (k == n) return;
  OwResident *r = &s->home[to];
  Forget(f, left, to);
  if (r->state == kHomeAsked) Move(f, OwFolkFind(f, r->from, r->home), left, to);
  else *r = (OwResident){.from = left, .home = to, .count = kTownHomes, .gen = ++s->arrivals};
  r->state = kHomeLived;
  Check(edits, seed, r, houses[k].x, houses[k].y);
  s->news = kTownCame;
  s->news_who = to;
}

void OwTownMorning(OwTowns *t, int i, OwFolks *f, const OwWorldEdits *edits, const OwFarm *farm, const OwBeds *beds, uint64_t seed, uint32_t clock) {
  OwTownSite *s = &t->site[i];
  int32_t left = s->x - kTownReach;
  OwPersona who;
  s->day = clock / kOwDayFrames;
  s->news = kTownQuiet;
  for (int h = 0; h < kTownHomes; h++) {
    OwResident *r = &s->home[h];
    if (r->state != kHomeLived) continue;
    const OwFolk *a = OwFolkFind(f, left, h);
    if (a && a->died) {
      if (s->day - (a->died - 1) / kOwDayFrames < kFolkMourning) continue;
    } else {
      OwResident now = *r;
      if (!Check(edits, seed, &now, r->bed_x, r->bed_y) && !Taken(s, h, now.bed_x, now.bed_y)) {
        *r = now;
        r->bad = 0;
        continue;
      }
      if (++r->bad <= 2) continue;
      s->news = kTownLeft;
      s->news_who = OwWhoLives(t, seed, left, h, 0, 0, &who);
    }
    Forget(f, left, h);
    *r = (OwResident){0};
  }
  if (!s->news) {
    Arrive(s, f, &t->haunts, edits, beds, seed);
    if (s->news) s->news_who = OwWhoLives(t, seed, left, s->news_who, 0, 0, &who);
  }
  int people = 0;
  for (int h = 0; h < kTownHomes; h++) {
    const OwFolk *a = OwFolkFind(f, left, h);
    people += s->home[h].state == kHomeLived && !(a && a->died);
  }
  bool supper = false;
  for (int k = 0; k < kFarmMax; k++) supper |= farm->plots[k].seed && abs(farm->plots[k].x - s->x) <= kTownReach && abs(farm->plots[k].y - s->y) <= 24;
  for (int x = s->x - kTownReach; people >= 4 && !supper && x <= s->x + kTownReach; x++)
    for (int y = s->y - 24; y <= s->y + 24; y++) {
      uint8_t tile;
      supper |= OwStoreFind(edits, x, y, &tile) && tile == kMatPot;
    }
  s->level = people >= 4 && supper ? 3 : people >= 2 ? 2 : 1;
}

int OwInviteTo(const OwTowns *t, int player, int32_t left, int home) {
  int best = -1;
  for (uint32_t i = 0; i < t->count; i++) {
    const OwTownSite *s = &t->site[i];
    bool room = false;
    for (int h = 0; h < kTownHomes; h++) {
      if (s->home[h].state == kHomeAsked && s->home[h].from == left && s->home[h].home == home) return -1;
      room |= s->home[h].state == kHomeEmpty;
    }
    if (room && s->founder == (uint32_t)player && (best < 0 || abs(s->x - left) < abs(t->site[best].x - left))) best = i;
  }
  return best;
}

void OwInvite(OwTownSite *s, int32_t left, int home, int count, int gen) {
  for (int h = 0; h < kTownHomes; h++)
    if (s->home[h].state == kHomeEmpty) {
      s->home[h] = (OwResident){.from = left, .home = home, .count = count, .gen = gen, .state = kHomeAsked};
      return;
    }
}
