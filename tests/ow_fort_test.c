// Strongholds (ticket 082): where they stand, that the world around them stays whole, and the parts' state.
#include "test.h"
#include "ow_boss.h"
#include "ow_fort.h"
#include "ow_story.h"
#include "ow_town.h"
#include "ow_village.h"
#include "ow_well.h"
#include "ow_world.h"
#include <stdlib.h>
#include <string.h>

static uint64_t seed;
static int Tile(int x, int y) { return OwGenTile(seed, x, y); }

static void Place(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 0);
  const OwFortDef *d = OwFortDefAt(0);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 1 && d->w == 60 && d->h == 30 && d->rooms == 9);
  CHECK((distance >= 150 && distance <= 350) || (distance <= -150 && distance >= -350));
  CHECK(s->top == 165 && s->y == 180);
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(0, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 1 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdRootHollow);
      int t = Tile(s->x + x, s->y + y);
      CHECK((t == kMatCastleStone) == OwFortCell(&fresh, 0, x, y));  // A fresh room needs no edits.
      CHECK(t == kMatCastleStone || t == kMatAir || (x < 0 && t == kMatLedge));
    }
  CHECK(!OwFortAt(seed, s->x + d->w, s->y, &sx, &sy) && !OwFortAt(seed, s->x - kFortApron - 1, s->y + 8, &sx, &sy));
  // The way down: from the open ground through a doorway, and never more than 3 rows between ledges.
  for (int side = -1; side <= 1; side += 2)
    for (int x = 3; x <= 6; x++)
      for (int up = 1; up <= 3; up++) CHECK(OwPassable(Tile(s->stump + side * x, s->ground - up)));
  int last = s->ground;
  for (int y = s->ground; y <= s->y + d->entry + 1; y++) {
    int ledges = 0;
    for (int x = s->stump - 2; x <= s->stump + 2; x++) ledges += Tile(x, y) == kMatLedge || Tile(x, y) == kMatCastleStone;
    for (int x = s->stump - 2; x <= s->stump + 2 && y <= s->y + d->entry; x++) CHECK(OwPassable(Tile(x, y)));
    if (!ledges) continue;
    CHECK(ledges == (y == s->y + d->entry + 1 ? 5 : 3) && y - last <= 3);
    last = y;
  }
  CHECK(last == s->y + d->entry + 1);
  for (int x = s->stump - 12; x <= s->stump + 12; x++) CHECK(!OwVillageAt(seed, x).count);
  // Bare dirt must be grass and covered dirt dirt, or the level table would read them as edits.
  for (int y = s->ground + 1; y < s->top + 62; y++)
    for (int x = s->left - 2; x < s->left + 82; x++) {
      int t = Tile(x, y);
      if (y > s->ground + 20 && (t == kMatDirt || t == kMatGrass)) CHECK((t == kMatGrass) == OwPassable(Tile(x, y - 1)));
    }
}

// Stronghold 2 has no stump: it lies in a grotto of its own, clear of the first.
static void Spore(void) {
  const OwFortSite *a = OwFortSiteAt(seed, 0), *s = OwFortSiteAt(seed, 1);
  const OwFortDef *d = OwFortDefAt(1);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 2 && d->w == 60 && d->h == 30 && d->rooms == 8);
  CHECK((distance >= 300 && distance <= 600) || (distance <= -300 && distance >= -600));
  CHECK(s->top == 215 && (s->left >= a->left + 80 || a->left >= s->left + 80 || s->top >= a->top + 60));
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(1, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 2 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdMushroomGrotto);
      int t = Tile(s->x + x, s->y + y);
      if (x < 0 || d->map[y][x] != '?') CHECK((t == kMatCastleStone) == OwFortCell(&fresh, 1, x, y));
      CHECK(t == kMatCastleStone || t == kMatAir || t == kMatCoin || t == kMatCoinBlock);
    }
  for (int y = s->ground - 20; y < s->y; y++) CHECK(!OwFortShaft(seed, s->stump, y));
}

// Stronghold 3 lies in a flooded maze. Its apron is a well with air over it, and everything is as wet as a fresh room says.
static void Sunken(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 2);
  const OwFortDef *d = OwFortDefAt(2);
  int distance = s->left + 40 - 16, sx, sy, depth, ways = 0;
  CHECK(d->number == 3 && d->w == 60 && d->h == 30 && d->rooms == 8);
  CHECK((distance >= 500 && distance <= 900) || (distance <= -500 && distance >= -900));
  CHECK(s->top == 265);
  for (int f = 0; f < 2; f++) {
    const OwFortSite *a = OwFortSiteAt(seed, f);
    CHECK(s->left >= a->left + 80 || a->left >= s->left + 80 || s->top >= a->top + 60);
  }
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(2, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 3 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdFloodedMaze);
      int t = Tile(s->x + x, s->y + y);
      CHECK(t == OwFortTile(&fresh, 2, x, y) || (x >= 0 && d->map[y][x] == 'o' && t == kMatCoin) || (x <= -6 && y == d->entry - 2 && t == kMatLedge));
    }
  // Air over the well, and a way there from the cavern around it.
  for (int y = d->entry - 9; y <= d->entry; y++)
    for (int x = -kFortApron + 1; x < -1; x++) CHECK(Tile(s->x + x, s->y + y) != kMatWater && OwPassable(Tile(s->x + x, s->y + y)));
  for (int y = d->entry - 9; y < d->entry - 5; y++) ways += OwPassable(Tile(s->x - kFortApron - 1, s->y + y)) + OwPassable(Tile(s->x + 8, s->y + y));
  for (int x = -kFortApron; x < 8; x++) ways += OwPassable(Tile(s->x + x, s->y + d->entry - 10));
  CHECK(ways >= 2);
}

// Stronghold 4 hangs in the open sky of a sky region, and a beanstalk with a cap every 3 rows leads up to it.
static void Tower(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 3);
  const OwFortDef *d = OwFortDefAt(3);
  int sx, sy, left, high = kOwWorld2H, distance = s->x + d->w / 2 - 16;
  CHECK(d->number == 4 && d->w == 30 && d->h == 60 && d->rooms == 8 && abs(distance) >= 700);
  for (int x = s->x - 13; x < s->x + d->w; x++) {
    int top = OwSurface2(seed, x);
    high = top < high ? top : high;
    CHECK(OwSurfaceBiome(seed, x) == kSurfaceSky && !OwVillageSite(seed, x, &left));
  }
  CHECK(s->y >= 0 && s->y + d->h == high - 12);
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(3, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 4 && sx == x && sy == y);
      int t = Tile(s->x + x, s->y + y);
      CHECK(t == OwFortTile(&fresh, 3, x, y) || (x >= 0 && d->map[y][x] == 'o' && t == kMatCoin));
    }
  // The way up: steps no more than 3 rows apart from the ground to the apron, and nothing solid in it.
  int floor = s->y + d->entry + 1, last = floor;
  for (int y = floor + 1; last < OwSurface2(seed, s->x - 12); y++) {
    int step = OwOneWay(Tile(s->x - 12, y)) || !OwPassable(Tile(s->x - 12, y));
    if (step) { CHECK(y - last <= 3); last = y; }
    for (int x = s->x - 13; x < s->x - 8; x++) CHECK(y >= OwSurface2(seed, x) || OwPassable(Tile(x, y)) || Tile(x, y) == kMatPipe);
    if (Tile(s->x - 12, y) == kMatPipe) break;
  }
}

// Stronghold 5 lies in a ghost cellar: where someone who can jump 4 rows gets to from (x, y), feet in cell y, one step of a flood.
enum { kReachW = 220, kReachH = 100 };
static bool g_reach[kReachH][kReachW];
static bool Free(int x, int y) { return OwPassable(Tile(x, y)) && OwPassable(Tile(x, y - 1)); }
static void Reach(int x0, int y0, int x, int y) {
  static int queue[kReachW * kReachH][2];
  int head = 0, tail = 0;
  memset(g_reach, 0, sizeof(g_reach));
  queue[tail][0] = x, queue[tail++][1] = y, g_reach[y - y0][x - x0] = true;
  while (head < tail) {
    x = queue[head][0], y = queue[head++][1];
    for (int up = 0; up <= 4 && Free(x, y - up); up++)
      for (int d = -1; d <= 1; d += 2)
        for (int k = 1; k <= 3 && Free(x + d * k, y - up); k++) {
          int nx = x + d * k, ny = y - up;
          while (Free(nx, ny) && OwPassable(Tile(nx, ny + 1)) && !OwOneWay(Tile(nx, ny + 1)) && ny < y0 + kReachH - 1) ny++;
          if (nx < x0 || nx >= x0 + kReachW || ny < y0 || ny >= y0 + kReachH - 1 || g_reach[ny - y0][nx - x0]) continue;
          g_reach[ny - y0][nx - x0] = true, queue[tail][0] = nx, queue[tail++][1] = ny;
        }
  }
}

static void Manor(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 4);
  const OwFortDef *d = OwFortDefAt(4);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 5 && d->w == 60 && d->h == 30 && d->rooms == 9);
  CHECK((distance >= 800 && distance <= 1300) || (distance <= -800 && distance >= -1300));
  for (int f = 0; f < 3; f++) {
    const OwFortSite *a = OwFortSiteAt(seed, f);
    CHECK(s->left >= a->left + 80 || a->left >= s->left + 80 || s->top >= a->top + 60);
  }
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(4, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 5 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdGhostCellar);
      int t = Tile(s->x + x, s->y + y);
      CHECK(t == OwFortTile(&fresh, 4, x, y) || (x < 0 && t == kMatLedge));
    }
  // Out of the apron, along the roof and up to the cellar's next tier, and back in from there.
  static bool above[kReachW];
  int x0 = s->x - 80, y0 = s->y - 40, ax = s->x - 5, ay = s->y + d->entry;
  Reach(x0, y0, ax, ay);
  CHECK(g_reach[s->y - 2 - y0][s->x + 50 - x0] || g_reach[s->y - 1 - y0][s->x + 50 - x0]);
  memcpy(above, g_reach[s->y - 7 - y0], sizeof(above));
  bool back = false;
  for (int x = s->x - x0; x < kReachW && !back; x++)
    if (above[x]) Reach(x0, y0, x0 + x, s->y - 7), back = g_reach[ay - y0][ax - x0];
  CHECK(back);
}

static int g_dug_x, g_dug_y;
static int Dug(int x0, int y0, int x1, int y1) { return g_dug_x >= x0 && g_dug_x <= x1 && g_dug_y >= y0 && g_dug_y <= y1; }
static int Everywhere(int x0, int y0, int x1, int y1) { return (void)y0, (void)y1, 100000 - (x0 + x1) / 2; }

// An old world: the new stronghold goes where nobody has dug, and stays there.
static void Ruins(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 5);
  const OwFortDef *d = OwFortDefAt(5);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 6 && d->w == 60 && d->h == 30 && d->rooms == 8 && OwFortHoused(5) && OwFortArenaGate(5, 7));
  CHECK((distance >= 1100 && distance <= 1700) || (distance <= -1100 && distance >= -1700));
  for (int f = 0; f < 5; f++) {
    const OwFortSite *a = OwFortSiteAt(seed, f);
    CHECK(s->left >= a->left + 80 || a->left >= s->left + 80 || s->top >= a->top + 60);
  }
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(5, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 6 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdCastleRuins);
      int t = Tile(s->x + x, s->y + y);
      CHECK(t == OwFortTile(&fresh, 5, x, y) || (x < 0 && t == kMatLedge) || (x >= 0 && t == kMatCoin && d->map[y][x] == 'o'));
    }
  // Off the apron, up to the hall over the roof, and back in; no lava beside the hole.
  int x0 = s->x - 80, y0 = s->y - 40, ax = s->x - 5, ay = s->y + d->entry, hx = s->x + 6, hy = s->y - 7;
  Reach(x0, y0, ax, ay);
  CHECK(g_reach[hy - y0][hx - x0]);
  Reach(x0, y0, hx, hy);
  CHECK(g_reach[ay - y0][ax - x0]);
  for (int y = -7; y < 0; y++)
    for (int x = -5; x < 8; x++) CHECK(Tile(s->x + x, s->y + y) != kMatLava);
}

// Stronghold 7 lies in the lava cave, right over the layer of lava, which it must not cut off.
static void Citadel(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 6);
  const OwFortDef *d = OwFortDefAt(6);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 7 && d->w == 60 && d->h == 30 && d->rooms == 8 && OwFortHoused(6) && OwFortArenaGate(6, 7));
  CHECK((distance >= 1500 && distance <= 2200) || (distance <= -1500 && distance >= -2200));
  for (int f = 0; f < 6; f++) {
    const OwFortSite *a = OwFortSiteAt(seed, f);
    CHECK(s->left >= a->left + 80 || a->left >= s->left + 80 || s->top >= a->top + 60);
  }
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(6, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 7 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdLavaCave);
      int t = Tile(s->x + x, s->y + y);
      CHECK(t == OwFortTile(&fresh, 6, x, y) || (x < 0 && t == kMatLedge) || (x >= 0 && t == kMatCoin && d->map[y][x] == 'o'));
      CHECK(t != kMatLava && t != kMatWater);  // Its own lava is no tile.
    }
  // Off the apron, and onto the roof: the lava cave hangs over it.
  int x0 = s->x - 80, y0 = s->y - 40, open = 0;
  Reach(x0, y0, s->x - 5, s->y + d->entry);
  CHECK(g_reach[s->y - 1 - y0][s->x - x0] && g_reach[s->y - 1 - y0][s->x + 40 - x0]);
  for (int y = -12; y < 0; y++)
    for (int x = -5; x < 60; x++) {
      open += y < -4 && OwPassable(Tile(s->x + x, s->y + y));
      CHECK(Tile(s->x + x, s->y + y) != kMatLava);
    }
  CHECK(open > 30);
  Reach(x0, y0, s->x + 40, s->y - 1);
  CHECK(g_reach[s->y + d->entry - y0][s->x - 5 - x0]);  // And in again.
}

// Bowser's castle: 180 x 30 at rows 468-497, straight below the first village, with an apron open to the cavern.
static void Castle(void) {
  const OwFortSite *s = OwFortSiteAt(seed, kFortCastle);
  const OwFortDef *d = OwFortDefAt(kFortCastle);
  OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 16));
  int sx, sy;
  CHECK(d->number == 8 && d->w == 180 && d->h == 30 && s->y == 468 && OwFortArenaGate(kFortCastle, 1));
  CHECK(abs(s->x - v.left) <= 16);
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      int room = OwFortRoomAt(kFortCastle, x, y), t = Tile(s->x + x, s->y + y);
      if (room < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 8 && sx == x && sy == y);
      CHECK(t == OwFortTile(&fresh, kFortCastle, x, y));
    }
  int hatches = 0;
  for (int r = 1; r <= d->rooms; r++) {
    CHECK(OwFortArenaGate(kFortCastle, r) == (r == 1));  // Larry is behind the first gate only.
    for (int i = d->room[r - 1].first; i < d->room[r - 1].first + d->room[r - 1].count; i++) {
      const OwFortPart *p = &d->parts[i];
      if (p->kind != kFortBeat || r > 12) continue;
      OwForts done = {0};
      done.save[kFortCastle].finished = 1 << (r - 1);
      CHECK(p->channel == 1 && !OwFortPartSolid(&done, kFortCastle, r, p));  // Or nobody could climb the shaft again.
      hatches++;
    }
  }
  CHECK(hatches);
  // Its torches: each burns for good once struck, also when the room starts over, and all together open the last door of their room.
  for (int r = 14; r <= 15; r++) {
    OwForts s = {0};
    s.use[0] = (OwFortUse){.fort = kFortCastle + 1, .room = r, .level = 16 * d->room[r - 1].off};
    const OwFortPart *door = NULL;
    const OwFortRoom *room = &d->room[r - 1];
    int torches = 0;
    for (int i = room->first; i < room->first + room->count; i++)
      if (d->parts[i].kind == kFortDoor && d->parts[i].channel == kFortTorch) door = &d->parts[i];
    CHECK(door);
    for (int i = room->first; i < room->first + room->count; i++) {
      const OwFortPart *p = &d->parts[i];
      if (p->kind != kFortLamp || p->channel != kFortTorch) continue;
      CHECK(OwFortPartSolid(&s, kFortCastle, r, door) && !OwFortBurns(&s, kFortCastle, r, p));
      CHECK(OwFortToggle(&s, kFortCastle, r, p) && OwFortBurns(&s, kFortCastle, r, p) && !OwFortToggle(&s, kFortCastle, r, p));
      torches++;
    }
    CHECK(torches == r - 11 && !OwFortPartSolid(&s, kFortCastle, r, door));
    uint8_t saved[kFortSaveBytes];
    OwFortPut(&s, saved);
    CHECK(OwFortGet(&s, saved, kFortMax) && !OwFortPartSolid(&s, kFortCastle, r, door));
  }
  for (int y = -7; y < d->entry; y++)  // The whole yard over the apron is air.
    for (int x = -kFortApron; x < 0; x++) CHECK(OwPassable(Tile(s->x + x, s->y + y)));
  for (int f = 0; f < kFortCastle; f++) CHECK(OwFortSiteAt(seed, f)->y + 30 < s->y - 7);
}

static void Old(void) {
  uint16_t place[kFortMax] = {0};
  OwFortSite first = *OwFortSiteAt(seed, 1);
  // Someone has dug below the village: the castle moves over, and the others stay.
  OwFortSite castle = *OwFortSiteAt(seed, kFortCastle);
  g_dug_x = castle.x + 90, g_dug_y = castle.y + 20;
  place[kFortCastle] = OwFortChoose(seed, kFortCastle, Dug, false);
  CHECK(OwFortSetPlaces(place));
  OwWorldForget();
  CHECK(OwFortSiteAt(seed, kFortCastle)->x != castle.x && OwFortSiteAt(seed, 1)->x == first.x);
  CHECK(!Dug(OwFortSiteAt(seed, kFortCastle)->x - 8, castle.y - 7, OwFortSiteAt(seed, kFortCastle)->x + 179, castle.y + 29));
  g_dug_x = first.x + 30, g_dug_y = first.y + 15;
  place[0] = OwFortChoose(seed, 0, Dug, false);
  CHECK(place[0] == OwFortChoose(seed, 0, NULL, false));
  int n = OwFortChoose(seed, 1, NULL, false);
  place[1] = OwFortChoose(seed, 1, Dug, false);
  CHECK(place[1] > n && OwFortSetPlaces(place) && !OwFortSetPlaces(place));
  OwWorldForget();
  CHECK(!OwFortAt(seed, g_dug_x, g_dug_y, &(int){0}, &(int){0}));
  Place(), Spore();
  place[1] = OwFortChoose(seed, 1, Everywhere, false);  // Nowhere is free: the least.
  CHECK(place[1] >= 1 && place[1] <= kFortPlaces);
  OwFortSetPlaces((uint16_t[kFortMax]){0}), OwWorldForget();
}

// A new world: the strongholds at their distances from the first village, clear of each other and with the castle under it.
static void Village(void) {
  static const int far[] = {350, 600, 900, 0, 1300, 1700, 2200};
  uint16_t place[kFortMax] = {0};
  int start = OwNearestVillageStart(seed, 16);
  for (int f = 0; f < OwFortCount(); f++) {
    place[f] = OwFortChoose(seed, f, NULL, true);
    CHECK(place[f] > kFortPlaces && place[f] <= 2 * kFortPlaces);
    OwFortSetPlaces(place);
    if (f < 7 && far[f]) CHECK(abs(OwFortSiteAt(seed, f)->x - start) <= far[f] + 40);
  }
  CHECK(abs(OwFortSiteAt(seed, kFortCastle)->x - start) <= 16);
  for (int a = 0; a < 7; a++)
    for (int b = 0; b < a; b++) {
      const OwFortSite *p = OwFortSiteAt(seed, a), *q = OwFortSiteAt(seed, b);
      CHECK(abs(p->left - q->left) >= 80 || abs(p->top - q->top) >= 60 || a == 3 || b == 3);
    }
  OwFortSetPlaces((uint16_t[kFortMax]){0}), OwWorldForget();
}

// Tickets 088a, 244, 245: the houses on the surface, at their distances, on ground of their own.
static void Houses(void) {
  static const int near[] = {400, 1200, 2500, 3000, 5000}, far[] = {700, 2000, 4000, 5000, 6500};
  int sx, sy, left, side[kOwHouses];
  for (int h = 0; h < kOwHouses; h++) {
    int f = kFortHouse + h;
    const OwFortSite *s = OwFortSiteAt(seed, f);
    const OwFortDef *d = OwFortDefAt(f);
    int distance = s->x + d->w / 2 - 16, x0 = s->x - kLotYard, x1 = s->x + d->w + kLotYard;
    CHECK(d->number == kOwHouse + h && d->w == (h == 4 ? 58 : 40) && d->h == 20 && d->rooms == (h == 4 ? 7 : 5) && !OwFortRect(seed, s->x + 5, s->y + 5));
    CHECK(abs(distance) >= near[h] && abs(distance) <= far[h]);
    side[h] = distance > 0;
    for (int k = 0; k < f; k++) {
      const OwFortSite *o = OwFortSiteAt(seed, k);
      if (k == 0) CHECK(o->stump < x0 - 6 || o->stump > x1 + 6);
      CHECK(o->x - 13 > x1 || o->x + OwFortDefAt(k)->w < x0 || o->y - 14 > s->ground);
    }
    for (int r = OwSurfaceRegion(seed, x0); r <= OwSurfaceRegion(seed, x1); r++) CHECK(OwWellInRegion(seed, r) < x0 || OwWellInRegion(seed, r) > x1);
    OwForts fresh = {0};
    for (int y = 0; y < d->h; y++)
      for (int x = -kFortApron; x < d->w; x++) {
        if (OwFortRoomAt(f, x, y) < 0) continue;
        CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == f + 1 && sx == x && sy == y);
        CHECK(Tile(s->x + x, s->y + y) == OwFortTile(&fresh, f, x, y));
      }
    // A way along the ground under the whole house, one step up to the porch, no more than 3 rows between steps beside it, and
    // bare dirt is grass.
    for (int x = x0 - kLotRamp, was = 0; x < x1 + kLotRamp; x++) {
      CHECK(!OwVillageSite(seed, x, &left));
      int y = s->ground - 13;
      while (Tile(x, y) < kMatGrass || Tile(x, y) > kMatBedrock) y++;
      CHECK(!was || abs(y - was) <= 3);
      was = y;
      if (x < x0 || x >= x1) continue;
      CHECK(y == s->ground && Tile(x, y + 1) != kMatGrass);
      for (int up = 1; up < kLotLegs; up++) CHECK(OwPassable(Tile(x, y - up)));
    }
    for (int x = s->x - 11; x < s->x - 8; x++) CHECK(Tile(x, s->ground - 2) == kMatLedge && Tile(x, s->ground - 3) == kMatAir && Tile(x, s->ground - 4) == kMatAir);
    CHECK(!strcmp(OwTownRefusal(&(OwTowns){0}, seed, x1 + kTownReach - 1, OwSurface2(seed, x1 + kTownReach - 1) - 1), "Too close to a ghost house."));
  }
  CHECK(side[0] != side[1]);
  // Where someone has built, no house comes.
  const OwFortSite was = *OwFortSiteAt(seed, kFortHouse);
  uint16_t place[kFortMax] = {0};
  g_dug_x = was.x + 45, g_dug_y = was.ground - 1;
  place[kFortHouse] = OwFortChoose(seed, kFortHouse, Dug, false);
  OwFortSetPlaces(place), OwWorldForget();
  CHECK(OwFortSiteAt(seed, kFortHouse)->x != was.x && !OwFortHouseAt(seed, g_dug_x, g_dug_y, &sx, &sy));
  OwFortSetPlaces((uint16_t[kFortMax]){0}), OwWorldForget();
}

static bool g_body;
static bool Body(int f, int sx, int sy) { return (void)f, (void)sx, (void)sy, g_body; }

static const OwFortPart *Part(int f, int room, int kind) {
  const OwFortRoom *r = &OwFortDefAt(f)->room[room - 1];
  for (int i = 0; i < r->count; i++)
    if (OwFortDefAt(f)->parts[r->first + i].kind == kind) return &OwFortDefAt(f)->parts[r->first + i];
  return NULL;
}

// What the game does when the tiles have caught up.
static void Settled(OwForts *s) { for (int i = 0; i < kFortUses; i++) s->use[i].dirty = 0; }
static void Stand(OwForts *s, int p, int room) { s->man[p] = (OwFortMan){1, room, 1, 0, 0, 0}; }

static void Rooms(void) {
  OwForts s = {0};
  int push;
  Stand(&s, 0, 0);
  CHECK(OwFortTick(&s, 1) == 1 && !s.use[0].fort);  // On the apron.
  Stand(&s, 0, 1);
  OwFortTick(&s, 1);
  const OwFortUse *u = OwFortUseOf(&s, 0, 1);
  const OwFortPart *sw = Part(0, 1, kFortSwitch), *door = Part(0, 1, kFortDoor);
  CHECK(u && u->fresh && u->enemies == 1 && u->clock == 1);
  CHECK(OwFortPartAt(&s, 0, 14, 7, &push) == door && OwFortPartAt(&s, 0, 14, 8, &push) == door && !OwFortPartAt(&s, 0, 14, 6, &push));
  CHECK(OwFortCell(&s, 0, 14, 8) && OwFortToggle(&s, 0, 1, sw) && !OwFortCell(&s, 0, 14, 7) && !OwFortCell(&s, 0, 14, 8));
  // Gone for less than a second: nothing happens. Longer: the room starts over.
  s.man[0].alive = 0;
  for (int i = 0; i < kFortEmptyFrames - 1; i++) OwFortTick(&s, 1);
  CHECK(!u->closing && !OwFortCell(&s, 0, 14, 8));
  Stand(&s, 0, 1);
  OwFortTick(&s, 1);
  CHECK(!u->empty);
  Stand(&s, 0, 0);
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(u->closing && OwFortCell(&s, 0, 14, 8));
  Settled(&s);
  OwFortTick(&s, 1);
  CHECK(!OwFortUseOf(&s, 0, 1));
  // Into room 2: room 1 is done, its door open and its switch dead, for a late player too.
  Stand(&s, 0, 1), OwFortTick(&s, 2);
  OwFortToggle(&s, 0, 1, sw);
  Stand(&s, 0, 2), Stand(&s, 1, 1), OwFortTick(&s, 2);
  CHECK(s.save[0].finished == 1 && !OwFortCell(&s, 0, 14, 8) && !OwFortToggle(&s, 0, 1, sw));
  Settled(&s), OwFortTick(&s, 2);
  CHECK(!OwFortUseOf(&s, 0, 1) && !OwFortCell(&s, 0, 14, 8));
  // Bridges: off, on, off, and there for good when the room is done.
  const OwFortPart *step = Part(0, 2, kFortBlock);
  CHECK(!OwFortCell(&s, 0, step->x, step->y));
  OwFortToggle(&s, 0, 2, Part(0, 2, kFortSwitch));
  CHECK(OwFortCell(&s, 0, step->x, step->y));
  OwFortToggle(&s, 0, 2, Part(0, 2, kFortSwitch));
  CHECK(!OwFortCell(&s, 0, step->x, step->y));
  Stand(&s, 0, 3), OwFortTick(&s, 2);
  CHECK(OwFortCell(&s, 0, step->x, step->y));
  // Push blocks: the lower one first; the upper falls into its place; both end where the file says.
  CHECK(OwFortCell(&s, 0, 48, 5) && OwFortCell(&s, 0, 48, 6));
  CHECK(!OwFortMove(&s, 0, 3, 1, 1, 0, true) && !OwFortMove(&s, 0, 3, 0, 0, 1, false));
  CHECK(OwFortMove(&s, 0, 3, 1, 1, 0, false) && OwFortMove(&s, 0, 3, 1, 0, 1, false) && OwFortMove(&s, 0, 3, 1, 0, 1, false));
  CHECK(!OwFortMove(&s, 0, 3, 1, 0, 1, false) && OwFortCell(&s, 0, 49, 8));
  CHECK(OwFortMove(&s, 0, 3, 0, 0, 1, false) && OwFortMove(&s, 0, 3, 0, 1, 0, false) && OwFortMove(&s, 0, 3, 0, 0, 1, false));
  CHECK(OwFortCell(&s, 0, 49, 7) && !OwFortCell(&s, 0, 48, 5) && !OwFortCell(&s, 0, 48, 6));
  Stand(&s, 0, 4), Stand(&s, 1, 4), OwFortTick(&s, 2);
  CHECK(OwFortCell(&s, 0, 49, 7) && OwFortCell(&s, 0, 49, 8) && s.save[0].finished == 7);
  // One switch, two effects.
  const OwFortPart *wall = Part(0, 4, kFortBlock);
  door = Part(0, 4, kFortDoor);
  CHECK(!OwFortCell(&s, 0, wall->x, wall->y) && OwFortCell(&s, 0, door->x, door->y));
  OwFortToggle(&s, 0, 4, Part(0, 4, kFortSwitch));
  CHECK(OwFortCell(&s, 0, wall->x, wall->y) && !OwFortCell(&s, 0, door->x, door->y));
  // A timer turns its channel off, so the next hit is an "on" again.
  Stand(&s, 0, 5), OwFortTick(&s, 2);
  CHECK(!OwFortCell(&s, 0, wall->x, wall->y));
  const OwFortPart *timed = Part(0, 5, kFortTimed);
  sw = Part(0, 5, kFortSwitch);
  OwFortToggle(&s, 0, 5, sw);
  for (int i = 1; i < 480; i++) OwFortTick(&s, 2);
  CHECK(OwFortOn(&s, 0, 5, 0) && OwFortCell(&s, 0, timed->x, timed->y));
  OwFortTick(&s, 2);
  CHECK(!OwFortOn(&s, 0, 5, 0) && !OwFortCell(&s, 0, timed->x, timed->y));
  OwFortToggle(&s, 0, 5, sw);
  CHECK(OwFortCell(&s, 0, timed->x, timed->y));
  // The key: one at a time, lost with its holder, spent on the lock, which stays open when the room resets.
  Stand(&s, 0, 6), Stand(&s, 1, 6), OwFortTick(&s, 2);
  const OwFortPart *lock = Part(0, 6, kFortLock);
  CHECK(OwFortKeyThere(&s, 0, 6) && !OwFortUnlock(&s, 0, 6, lock, 0));
  s.key[1] = 1;
  OwFortTick(&s, 2);
  CHECK(!OwFortKeyThere(&s, 0, 6) && !OwFortUnlock(&s, 0, 6, lock, 0));
  OwFortTick(&s, 1);  // Player 2 left the game.
  CHECK(!s.key[1] && OwFortKeyThere(&s, 0, 6));
  s.key[0] = 1, Stand(&s, 0, 0), OwFortTick(&s, 1);
  CHECK(!s.key[0]);  // Carried out onto the apron.
  s.key[0] = 1, Stand(&s, 0, 6), OwFortTick(&s, 1);
  CHECK(OwFortUnlock(&s, 0, 6, lock, 0) && !s.key[0] && !OwFortKeyThere(&s, 0, 6) && !OwFortCell(&s, 0, lock->x, lock->y));

  // Saved and loaded, halfway through a room.
  OwFortToggle(&s, 0, 6, Part(0, 6, kFortSwitch));
  s.save[0].checkpoint = 7, s.save[0].chests[2] = 2;
  uint8_t a[kFortSaveBytes], b[kFortSaveBytes];
  static OwForts t;
  OwFortPut(&s, a);
  CHECK(OwFortGet(&t, a, kFortMax));
  OwFortPut(&t, b);
  CHECK(!memcmp(a, b, sizeof(a)) && t.save[0].finished == 31 && t.save[0].locks == 1 && OwFortOn(&t, 0, 6, 0));
  a[1] = 4;  // Room 11 of 9.
  CHECK(!OwFortGet(&t, a, kFortMax));

  // Four players leaving four rooms for four others never run out of entries for long.
  s = (OwForts){0};
  for (int p = 0; p < 4; p++) Stand(&s, p, 1 + p);
  for (int i = 0; i < 3; i++) OwFortTick(&s, 4), Settled(&s);
  for (int p = 0; p < 4; p++) Stand(&s, p, 5 + p);
  for (int i = 0; i < 3; i++) OwFortTick(&s, 4), Settled(&s);
  for (int p = 0; p < 4; p++) CHECK(OwFortUseOf(&s, 0, 5 + p) || OwFortDone(&s, 0, 5 + p));
  CHECK(!OwFortDone(&s, 0, 8));
  // The boss's room: open towards the lantern, shut towards the vault until he is beaten.
  const OwFortPart *in = Part(0, 7, kFortGate), *out = Part(0, 8, kFortGate);
  CHECK(OwFortBossRoom(0, 8) && !OwFortBossRoom(0, 7) && !OwFortCell(&s, 0, in->x, in->y));
  CHECK(OwFortCell(&s, 0, out->x, out->y) && OwFortCell(&s, 0, out->x, out->y - 1));
  CHECK(OwFortBossBeaten(&s, 0) && !OwFortBossBeaten(&s, 0) && OwFortDone(&s, 0, 8) && !OwFortCell(&s, 0, out->x, out->y));
}

static void Caps(void) {
  OwForts s = {0};
  int push;
  s.man[0] = (OwFortMan){2, 3, 1, 0, 0, 0};
  OwFortTick(&s, 1);
  const OwFortPart *cap = Part(1, 3, kFortCap), *sw = Part(1, 3, kFortSwitch);
  CHECK(!cap->a && cap->b && OwFortCell(&s, 1, cap->x, cap->y) && !OwFortBounces(&s, 1, cap->x, cap->y));
  OwFortToggle(&s, 1, 3, sw);
  CHECK(OwFortBounces(&s, 1, cap->x, cap->y) && OwFortBounces(&s, 1, cap->x + 1, cap->y) && !OwFortBounces(&s, 1, cap->x + 2, cap->y));
  OwFortToggle(&s, 1, 3, sw);
  CHECK(!OwFortBounces(&s, 1, cap->x, cap->y));
  // Alone in room 3 with the switch on, then gone: the cap sleeps again.
  OwFortToggle(&s, 1, 3, sw);
  s.man[0] = (OwFortMan){2, 0, 1, 0, 0, 0};
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(!OwFortBounces(&s, 1, cap->x, cap->y));
  Settled(&s), OwFortTick(&s, 1);
  // The cork: the cap sleeps until it is off both halves, and again when the room starts over.
  s.man[0] = (OwFortMan){2, 5, 1, 0, 0, 0};
  OwFortTick(&s, 1);
  const OwFortPart *cork = Part(1, 5, kFortPush);
  CHECK(OwFortPartAt(&s, 1, cork->x, cork->y + 1, &push)->kind == kFortCap);
  CHECK(!OwFortBounces(&s, 1, cork->x, cork->y + 1) && !OwFortBounces(&s, 1, cork->x - 1, cork->y + 1));
  CHECK(OwFortMove(&s, 1, 5, 0, -1, 0, false) && !OwFortBounces(&s, 1, cork->x, cork->y + 1));
  CHECK(OwFortMove(&s, 1, 5, 0, -1, 0, false) && OwFortBounces(&s, 1, cork->x, cork->y + 1));
  s.man[0].room = 0;
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(!OwFortBounces(&s, 1, cork->x, cork->y + 1));
  // The gate to a boss in an arena stays shut until he is beaten; then the vault is open too.
  const OwFortPart *gate = Part(1, 7, kFortGate);
  CHECK(OwFortCell(&s, 1, gate->x, gate->y) && OwFortCell(&s, 1, gate->x, gate->y - 1));
  CHECK(OwFortArenaGate(1, 7) && !OwFortArenaGate(1, 8) && !OwFortArenaGate(0, 7) && !OwFortArenaGate(0, 8));
  CHECK(OwFortBossBeaten(&s, 1) && !OwFortBossBeaten(&s, 1) && OwFortDone(&s, 1, 7) && !OwFortCell(&s, 1, gate->x, gate->y));
  CHECK(Part(1, 8, kFortChest)->a == kFortChestReward && Part(1, 8, kFortPipe));
  CHECK(OwFortStalk(1, 5, 28) == 0 && OwFortStalk(1, 28, 28) == 1 && OwFortStalk(1, 29, 27) == 2 && !OwFortStalk(1, 30, 27));
}

static void Water(void) {
  int dx = 0;
  OwForts s = {0}, copy;
  uint8_t bytes[kFortSaveBytes];
  s.man[0] = (OwFortMan){3, 1, 1, 0, 0, 0};
  OwFortTick(&s, 1);
  const OwFortUse *u = OwFortUseOf(&s, 2, 1);
  const OwFortPart *valve = Part(2, 1, kFortSwitch), *raft = Part(2, 1, kFortRaft);
  CHECK(valve->a && OwFortLevel(&s, 2, 1) == 12 * 16 && OwFortTile(&s, 2, 7, 11) == kMatAir && OwFortTile(&s, 2, 7, 12) == kMatWater);
  CHECK(OwFortLevel(&s, 2, 0) == kFortDry && OwFortLevel(&s, 2, 7) == kFortDry && OwFortLevel(&s, 0, 1) == kFortDry);
  OwFortFlow(&s, 2, 1, Body);
  CHECK(u->level == 12 * 16);  // It rests.
  // Six rows at a row per 16 frames, with the raft on it, and the same from a save in between.
  OwFortToggle(&s, 2, 1, valve);
  for (int i = 0; i < 40; i++) OwFortFlow(&s, 2, 1, Body);
  CHECK(u->level == 12 * 16 - 40 && OwFortTile(&s, 2, 7, 10) == kMatWater && OwFortTile(&s, 2, 7, 9) == kMatAir);
  CHECK(OwFortRaftTop(&s, 2, 1, raft) == u->level && OwFortRaftUnder(&s, 2, 1, raft->x * 16, u->level, &dx) == u->level);
  CHECK(OwFortRaftUnder(&s, 2, 1, raft->x * 16 - 12, u->level, &dx) < 0 && OwFortRaftUnder(&s, 2, 1, raft->x * 16, u->level + 8, &dx) < 0);
  OwFortPut(&s, bytes);
  CHECK(OwFortGet(&copy, bytes, kFortMax) && OwFortLevelRow(copy.use[0].level) == OwFortLevelRow(u->level));
  CHECK(bytes[8 * kFortMax + 31] == 10);
  bytes[8 * kFortMax + 31] = 13;
  CHECK(!OwFortGet(&copy, bytes, kFortMax));
  for (int i = 0; i < 56; i++) OwFortFlow(&s, 2, 1, Body);
  CHECK(u->level == 6 * 16);
  OwFortFlow(&s, 2, 1, Body);
  CHECK(u->level == 6 * 16);
  // Left alone, the room starts over. Finished, the water still goes where it stays.
  s.man[0].room = 0;
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(OwFortLevel(&s, 2, 1) == 12 * 16 && !OwFortOn(&s, 2, 1, 0));
  Settled(&s), OwFortTick(&s, 1);
  s.man[0].room = 1, OwFortTick(&s, 1);
  s.man[0].room = 2, OwFortTick(&s, 1);
  for (int i = 0; i < 95; i++) OwFortFlow(&s, 2, 1, Body), Settled(&s), OwFortTick(&s, 1);
  CHECK(OwFortDone(&s, 2, 1) && OwFortUseOf(&s, 2, 1) && OwFortLevel(&s, 2, 1) == 6 * 16 + 1);
  OwFortFlow(&s, 2, 1, Body), Settled(&s), OwFortTick(&s, 1);
  CHECK(!OwFortUseOf(&s, 2, 1) && OwFortLevel(&s, 2, 1) == 6 * 16);

  // A push block on the raft goes with it, lifts who stands on it, and waits for a body in its way.
  s.man[0].room = 5, OwFortTick(&s, 1);
  OwFortUse *w = (OwFortUse *)OwFortUseOf(&s, 2, 5);
  raft = Part(2, 5, kFortRaft);
  w->push[0][0] = raft->x + 1, w->push[0][1] = raft->y - 1;
  CHECK(!OwFortMove(&s, 2, 5, 0, 0, 1, false));  // The raft holds it.
  int start = w->level, x = (raft->x + 1) * 16;
  CHECK(OwFortRaftUnder(&s, 2, 5, x, start - 16, &dx) == start - 16 && OwFortRaftUnder(&s, 2, 5, x, start, &dx) == start);
  OwFortToggle(&s, 2, 5, Part(2, 5, kFortSwitch));
  g_body = true;
  for (int i = 0; i < 40; i++) OwFortFlow(&s, 2, 5, Body);
  CHECK(w->level == start - 15 && w->push[0][1] == raft->y - 1);
  g_body = false;
  OwFortFlow(&s, 2, 5, Body);
  CHECK(w->level == start - 16 && w->push[0][1] == raft->y - 2);
  CHECK(OwFortRaftUnder(&s, 2, 5, x, w->level - 16, &dx) == w->level - 16);

  // The door of room 6 shuts by itself after 8 seconds.
  s.man[0].room = 6, OwFortTick(&s, 1);
  const OwFortPart *door = Part(2, 6, kFortDoor), *sw = NULL;
  const OwFortRoom *r = &OwFortDefAt(2)->room[5];
  for (int i = r->first; i < r->first + r->count; i++)
    if (OwFortDefAt(2)->parts[i].kind == kFortSwitch && OwFortDefAt(2)->parts[i].channel == door->channel) sw = &OwFortDefAt(2)->parts[i];
  CHECK(door->a == 8 && OwFortCell(&s, 2, door->x, door->y) && OwFortToggle(&s, 2, 6, sw) && !OwFortCell(&s, 2, door->x, door->y));
  for (int i = 0; i < 479; i++) OwFortTick(&s, 1);
  CHECK(!OwFortCell(&s, 2, door->x, door->y));
  OwFortTick(&s, 1);
  CHECK(OwFortCell(&s, 2, door->x, door->y));
}

// The beats and lifts of the cloud tower.
static void Clouds(void) {
  static OwForts s;
  int x, y, dx = 0;
  s.man[0] = (OwFortMan){4, 1, 1, 0, 0, 0};
  const OwFortPart *beat = Part(3, 1, kFortBeat);
  const OwFortSite *site = OwFortSiteAt(seed, 3);
  CHECK(beat->a == 240 && beat->b == 150 && !beat->c && OwFortCell(&s, 3, beat->x, beat->y));
  CHECK(Tile(site->x + beat->x, site->y + beat->y) == kMatCastleStone);
  for (int i = 1; i <= 480; i++) {
    OwFortTick(&s, 1);
    CHECK(OwFortBeatLeft(&s, 3, 1, beat) == (i % 240 < 150 ? 150 - i % 240 : 0));
    CHECK(OwFortCell(&s, 3, beat->x, beat->y) == (i % 240 < 150));
    if (i % 240 == 0 || i % 240 == 150) CHECK(s.use[0].dirty);
    Settled(&s);
  }
  // Left, the room starts over; finished, its beats are there for good.
  s.man[0].room = 0;
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(OwFortBeatLeft(&s, 3, 1, beat) == 150);
  Settled(&s), OwFortTick(&s, 1);
  s.man[0].room = 2;
  for (int i = 0; i < 200; i++) {
    OwFortTick(&s, 1), Settled(&s);
    CHECK(OwFortCell(&s, 3, beat->x, beat->y));
  }
  // A lift waits, goes a pixel a frame, waits, and comes back; its rider goes with it.
  s = (OwForts){0}, s.man[0] = (OwFortMan){4, 2, 1, 0, 0, 0};
  const OwFortPart *lift = Part(3, 2, kFortLift);
  int way = 16 * (lift->x - lift->a), round = 2 * (kFortLiftWait + way), from = 0, sum = 0;
  CHECK(way > 0 && lift->channel == kFortChannels);
  OwFortTick(&s, 1), Settled(&s);
  OwFortLiftAt(&s, 3, 2, lift, &from, &y);
  CHECK(from == lift->x * 16 && y == lift->y * 16 && !OwFortCell(&s, 3, lift->x, lift->y));
  for (int i = 2; i <= round; i++) {
    OwFortTick(&s, 1);
    int step = OwFortLiftAt(&s, 3, 2, lift, &x, &y);
    CHECK(x - from == step && abs(step) <= 1);
    CHECK(OwFortRaftUnder(&s, 3, 2, x + 16, y, &dx) == y && dx == step);
    if (i >= kFortLiftWait + way && i <= round / 2) CHECK(x == lift->a * 16);
    from = x, sum += abs(step);
    if (i == 100) {  // Someone goes on ahead: the room is done, but the lift does not jump.
      s.man[1] = (OwFortMan){4, 3, 1, 0, 0, 0};
      OwFortTick(&s, 2), i++;
      OwFortLiftAt(&s, 3, 2, lift, &from, &y);
      CHECK(OwFortDone(&s, 3, 2) && from == x - 1);
      sum++;
    }
    Settled(&s);
  }
  CHECK(sum >= 2 * way - 3 && abs(from - lift->x * 16) <= 1);
  s.man[0] = (OwFortMan){0};
  OwFortTick(&s, 1), Settled(&s), OwFortTick(&s, 1);
  CHECK(!OwFortUseOf(&s, 3, 2));
  // One on a channel stays at home until it is called, and goes home when its time is up.
  s = (OwForts){0}, s.man[0] = (OwFortMan){4, 6, 1, 0, 0, 0};
  lift = Part(3, 6, kFortLift), way = 16 * (lift->a - lift->x);
  for (int i = 0; i < 300; i++) OwFortTick(&s, 1);
  CHECK(!OwFortLiftAt(&s, 3, 6, lift, &x, &y) && x == lift->x * 16 && lift->c == 10);
  CHECK(OwFortToggle(&s, 3, 6, Part(3, 6, kFortSwitch)));
  for (int i = 0; i < 599; i++) OwFortTick(&s, 1);
  CHECK(OwFortOn(&s, 3, 6, 0));
  OwFortTick(&s, 1);
  CHECK(!OwFortOn(&s, 3, 6, 0));
  for (int i = 0; i < 2 * (kFortLiftWait + way); i++) OwFortTick(&s, 1);
  OwFortLiftAt(&s, 3, 6, lift, &x, &y);
  CHECK(x == lift->x * 16);
  // Lemmy's gate, and the vault behind it.
  CHECK(OwFortArenaGate(3, 7) && OwFortHoused(3) && Part(3, 8, kFortChest)->a == kFortChestReward && Part(3, 8, kFortPipe) && OwFortHoused(0) && OwFortHoused(1));
  CHECK(OwFortCell(&s, 3, Part(3, 7, kFortGate)->x, Part(3, 7, kFortGate)->y));
}

// Into a room whose predecessors were finished long ago: it is s->use[0].
static void Enter(OwForts *s, int room) {
  *s = (OwForts){0}, s->man[0] = (OwFortMan){5, room, 1, 0, 0, 0}, s->save[4].finished = (1 << (room - 1)) - 1;
  OwFortTick(s, 1), Settled(s);
}

static void Lamps(void) {
  static OwForts s;
  int x, y, x2, y2;
  Enter(&s, 2);
  const OwFortPart *lamp = Part(4, 2, kFortLamp), *shy = Part(4, 2, kFortShy);
  // Dark, the wall stands; the lamp opens it for its time, and hit again it starts over but never goes out.
  CHECK(OwFortCell(&s, 4, shy->x, shy->y) && Tile(OwFortSiteAt(seed, 4)->x + shy->x, OwFortSiteAt(seed, 4)->y + shy->y) == kMatCastleStone);
  CHECK(OwFortToggle(&s, 4, 2, lamp) && !OwFortCell(&s, 4, shy->x, shy->y) && s.use[0].dirty);
  CHECK(OwFortLit(&s, 4, 2, lamp->x + 3, lamp->y + 4) && !OwFortLit(&s, 4, 2, lamp->x - 4, lamp->y + 4));
  for (int i = 0; i < 200; i++) OwFortTick(&s, 1);
  CHECK(OwFortToggle(&s, 4, 2, lamp) && OwFortOn(&s, 4, 2, 0));
  for (int i = 0; i < 60 * lamp->a - 1; i++) OwFortTick(&s, 1), Settled(&s);
  CHECK(!OwFortCell(&s, 4, shy->x, shy->y) && !s.use[0].dirty);
  OwFortTick(&s, 1);
  CHECK(OwFortCell(&s, 4, shy->x, shy->y) && s.use[0].dirty);
  // Left and entered again it is dark; finished it is light, and only the bridges stay.
  Settled(&s), OwFortToggle(&s, 4, 2, lamp), s.man[0].room = 1;
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  Settled(&s), OwFortTick(&s, 1), s.man[0].room = 2, OwFortTick(&s, 1);
  CHECK(OwFortUseOf(&s, 4, 2) && !OwFortOn(&s, 4, 2, 0) && OwFortCell(&s, 4, shy->x, shy->y));
  Enter(&s, 3);
  CHECK(OwFortDone(&s, 4, 2) && OwFortLit(&s, 4, 2, 0, 0) && !OwFortCell(&s, 4, shy->x, shy->y));
  const OwFortRoom *r = &OwFortDefAt(4)->room[1];
  for (const OwFortPart *p = OwFortDefAt(4)->parts + r->first, *end = p + r->count; p < end; p++)
    if (p->kind == kFortShy) CHECK(OwFortCell(&s, 4, p->x, p->y) == p->a);
  // Doors to elsewhere: all work, but once the room is done the false one is only paint.
  const OwFortPart *fake = Part(4, 2, kFortHatch);
  CHECK(!fake->c && !OwFortEnter(&s, 4, 2, fake, &x, &y));
  Enter(&s, 2);
  CHECK(OwFortEnter(&s, 4, 2, fake, &x, &y) && x == 21 && y == 2);
  // Two lamps, one door, and the ghosts' circle: five of them, back where they were after a round.
  Enter(&s, 5);
  const OwFortPart *door = Part(4, 5, kFortDoor), *ring = Part(4, 5, kFortRing);
  s.use[0].channels = 1; CHECK(OwFortCell(&s, 4, door->x, door->y));
  s.use[0].channels = 2; CHECK(OwFortCell(&s, 4, door->x, door->y));
  s.use[0].channels = 3; CHECK(!OwFortCell(&s, 4, door->x, door->y));
  for (int i = 0; i < 5; i++) {
    CHECK(OwFortRingBoo(&s, 4, 5, ring, i, &x, &y));
    int dx = x - (ring->x + 1) * 16, dy = y - (ring->y + 1) * 16;
    CHECK(abs(dx * dx + dy * dy - 64 * 64) < 300);
  }
  CHECK(!OwFortRingBoo(&s, 4, 5, ring, 5, &x, &y) && OwFortRingBoo(&s, 4, 5, ring, 0, &x, &y));
  for (int i = 0; i < 420; i++) OwFortTick(&s, 1);
  CHECK(OwFortRingBoo(&s, 4, 5, ring, 0, &x2, &y2) && x2 == x && y2 == y);
  CHECK(OwFortHaunted(4, 3) && !OwFortHaunted(4, 5));
  // Four doors in turn; a wrong one puts out all candles and leads to the start.
  Enter(&s, 6);
  const OwFortPart *turn[5] = {0}, *start = Part(4, 6, kFortStart);
  r = &OwFortDefAt(4)->room[5];
  for (const OwFortPart *p = OwFortDefAt(4)->parts + r->first, *end = p + r->count; p < end; p++)
    if (p->kind == kFortOrder) turn[p->c] = p;
  CHECK(OwFortEnter(&s, 4, 6, turn[1], &x, &y) && x == turn[1]->a && y == turn[1]->b && s.use[0].channels == 1);
  CHECK(OwFortEnter(&s, 4, 6, turn[3], &x, &y) && x == start->x && y == start->y && !s.use[0].channels);
  for (int i = 1; i <= 4; i++) CHECK(OwFortEnter(&s, 4, 6, turn[i], &x, &y) && x == turn[i]->a && y == turn[i]->b);
  // The key falls through what the light took away, and lands on the floor.
  Enter(&s, 7);
  const OwFortPart *key = Part(4, 7, kFortChest);
  CHECK(key->c && s.use[0].push[0][0] == key->x && s.use[0].push[0][1] == key->y);
  CHECK(!OwFortMove(&s, 4, 7, 0, 0, 1, false));
  CHECK(OwFortToggle(&s, 4, 7, Part(4, 7, kFortLamp)));
  while (OwFortMove(&s, 4, 7, 0, 0, 1, false)) {}
  CHECK(s.use[0].push[0][0] == key->x && s.use[0].push[0][1] == 28);
  CHECK(!OwFortCell(&s, 4, key->x, 28) && OwFortPartAt(&s, 4, key->x, 28, &x) == key && OwFortPartAt(&s, 4, key->x, key->y, &x) != key);
  // It is saved where it lies.
  static OwForts back;
  static uint8_t buf[kFortSaveBytes];
  OwFortPut(&s, buf);
  CHECK(OwFortGet(&back, buf, kFortMax) && !memcmp(&back.use[0].push, &s.use[0].push, sizeof(s.use[0].push)));
  CHECK(OwFortArenaGate(4, 8) && OwFortHoused(4) && Part(4, 9, kFortChest)->a == kFortChestReward && Part(4, 9, kFortPipe));
}

// Whatever was done to a room of the manor, whoever comes back to it finds it as it was.
static bool g_weight;
static bool Rests(int f, int sx, int sy) { (void)sx, (void)sy; return f == 5 && g_weight; }

// Stronghold 6: its crushers go by the clock and rest on a block, its plates follow what is on them, its key runs out.
static void Press(void) {
  static OwForts s;
  int act, last = 0, falls = 0, lowest = 0;
  s = (OwForts){0}, s.man[0] = (OwFortMan){6, 1, 1, 0, 0, 0};
  OwFortTick(&s, 1), Settled(&s);
  const OwFortPart *c = Part(5, 1, kFortCrusher);
  int top = (c->y + 1) * 16, floor = (c->b + 1) * 16, warned = 0;
  for (int i = 0; i < 2 * c->a; i++) {
    int y = OwFortCrusherAt(&s, 5, 1, c, &act);
    CHECK(y >= top && y <= floor && (!i || (y - last <= 4 && last - y <= 1)));
    if (act == kFortCrushWarn) { warned++; CHECK(y == top); }
    if (act == kFortCrushFall && i && last == top) { falls++; CHECK(warned >= kFortCrushShake); warned = 0; }
    lowest = y > lowest ? y : lowest, last = y;
    OwFortTick(&s, 1);
  }
  CHECK(falls >= 1 && lowest == floor);

  // A block and a weight hold a plate; without either it goes off at once.
  s = (OwForts){0}, s.man[0] = (OwFortMan){6, 2, 1, 0, 0, 0}, s.save[5].finished = 1;
  OwFortTick(&s, 1), Settled(&s);
  const OwFortPart *door = Part(5, 2, kFortDoor);
  CHECK(!OwFortWeigh(&s, 5, 2, Rests) && OwFortCell(&s, 5, door->x, door->y));
  g_weight = true;
  CHECK(OwFortWeigh(&s, 5, 2, Rests) && !OwFortCell(&s, 5, door->x, door->y));
  g_weight = false;
  CHECK(OwFortWeigh(&s, 5, 2, Rests) && OwFortCell(&s, 5, door->x, door->y));
  while (OwFortMove(&s, 5, 2, 0, 1, 0, false)) {}
  CHECK(OwFortWeigh(&s, 5, 2, Rests) && !OwFortCell(&s, 5, door->x, door->y));

  // Under the press: a crusher rests on the block, which then stays where it is.
  s = (OwForts){0}, s.man[0] = (OwFortMan){6, 4, 1, 0, 0, 0}, s.save[5].finished = 7;
  OwFortTick(&s, 1), Settled(&s);
  c = Part(5, 4, kFortCrusher);
  s.use[0].push[0][0] = c->x, s.use[0].push[0][1] = c->b;
  lowest = 0;
  bool moved = false;
  for (int i = 0; i < c->a; i++) {
    int y = OwFortCrusherAt(&s, 5, 4, c, &act);
    lowest = y > lowest ? y : lowest;
    if (y == c->b * 16) moved |= OwFortMove(&s, 5, 4, 0, -1, 0, false);
    OwFortTick(&s, 1);
  }
  CHECK(lowest == c->b * 16 && !moved);

  // The key goes back when its time is up, unless its lock is open by then.
  for (int open = 0; open < 2; open++) {
    s = (OwForts){0}, s.man[0] = (OwFortMan){6, 6, 1, 0, 0, 0}, s.save[5].finished = 31;
    OwFortTick(&s, 1), Settled(&s);
    const OwFortPart *key = Part(5, 6, kFortChest), *lock = Part(5, 6, kFortLock);
    OwFortTakeKey(&s, 5, 6, key, 0);
    CHECK(s.key[0] == 6 && !OwFortKeyThere(&s, 5, 6) && OwFortKeyLeft(&s, 5) == 60 * key->c);
    for (int i = 0; i < 60 * key->c - 1; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(s.key[0] == 6);
    if (open) CHECK(OwFortUnlock(&s, 5, 6, lock, 0));
    for (int i = 0; i < 3; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(!s.key[0] && OwFortKeyThere(&s, 5, 6) == !open && OwFortDone(&s, 5, 6) == open);
    CHECK(OwFortCell(&s, 5, lock->x, lock->y) == !open);
  }
}

// The same for the ruins: plates, blocks, crushers and the key's half minute.
// The castle's dark gallery: a blow does nothing to lamps that a plate holds.
static void Gallery(void) {
  enum { kRoom = 9 };
  OwForts s = {0};
  s.man[0] = (OwFortMan){kFortCastle + 1, kRoom, 1, 0, 0, 0}, s.save[kFortCastle].finished = (1 << (kRoom - 1)) - 1;
  OwFortTick(&s, 1);
  const OwFortPart *lamp = Part(kFortCastle, kRoom, kFortLamp), *wall = Part(kFortCastle, kRoom, kFortShy), *plate = Part(kFortCastle, kRoom, kFortPlate);
  int push = 0;
  const OwFortPart *block = Part(kFortCastle, kRoom, kFortPush);
  CHECK(!OwFortToggle(&s, kFortCastle, kRoom, lamp) && !OwFortWeigh(&s, kFortCastle, kRoom, Rests) && OwFortCell(&s, kFortCastle, wall->x, wall->y));
  while (OwFortMove(&s, kFortCastle, kRoom, 0, 0, 1, false) || OwFortMove(&s, kFortCastle, kRoom, 0, -1, 0, false)) {}  // Off its shelf and to the left.
  CHECK(OwFortPartAt(&s, kFortCastle, plate->x, plate->y, &push) == block && OwFortWeigh(&s, kFortCastle, kRoom, Rests));
  CHECK(OwFortLit(&s, kFortCastle, kRoom, wall->x, wall->y) && !OwFortCell(&s, kFortCastle, wall->x, wall->y));
  CHECK(!OwFortToggle(&s, kFortCastle, kRoom, lamp) && OwFortLit(&s, kFortCastle, kRoom, wall->x, wall->y));
}

static void AgainRuins(void) {
  static OwForts s;
  CHECK(Part(5, 8, kFortChest)->a == kFortChestReward && Part(5, 8, kFortPipe));
  for (int room = 1; room <= 6; room++) {
    s = (OwForts){0}, s.man[0] = (OwFortMan){6, room, 1, 0, 0, 0}, s.save[5].finished = (1 << (room - 1)) - 1;
    OwFortTick(&s, 1), Settled(&s);
    OwFortUse fresh = s.use[0];
    g_weight = true, OwFortWeigh(&s, 5, room, Rests), g_weight = false;
    if (room >= 2 && room <= 4) CHECK(OwFortMove(&s, 5, room, 0, room == 4 ? -1 : 1, 0, false));
    if (room == 6) OwFortTakeKey(&s, 5, 6, Part(5, 6, kFortChest), 0);
    for (int i = 0; i < 100; i++) OwFortTick(&s, 1);
    CHECK(memcmp(&s.use[0], &fresh, sizeof(fresh)));
    s.man[0].room = 0;
    for (int i = 0; i <= kFortEmptyFrames; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(!OwFortUseOf(&s, 5, room));
    s.man[0].room = room;
    OwFortTick(&s, 1), Settled(&s);
    CHECK(!memcmp(&s.use[0], &fresh, sizeof(fresh)) && !s.key[0]);
  }
}

// Ticket 087e: the lava. A man stands at the start of the room, or at `x`.
static int Lava(const OwForts *s, int room) {
  const OwFortRoom *r = &OwFortDefAt(6)->room[room - 1];
  CHECK(OwFortLava(s, 6, room, r->left - 1) == kFortDry && OwFortLava(s, 6, room, r->right + 1) == kFortDry && OwFortLevel(s, 6, room) == kFortDry);
  return OwFortLava(s, 6, room, r->left);
}

static void Guard(void) {  // Ticket 089c: Reznor's bridge lies over lava, and the door behind it opens on his channel alone.
  static OwForts s;
  enum { kRoom = 11 };
  const OwFortPart *g = OwFortGuardOf(kFortCastle, kRoom), *door = Part(kFortCastle, kRoom, kFortDoor), *start = Part(kFortCastle, kRoom, kFortStart);
  CHECK(g && !OwFortGuardOf(kFortCastle, kRoom - 1) && !OwFortBossRoom(kFortCastle, kRoom) && g->b - g->a + 1 == 2 * kReznorPairs);
  s.save[kFortCastle].finished = (1 << (kRoom - 1)) - 1;
  s.man[0] = (OwFortMan){kFortCastle + 1, kRoom, 1, 0, start->x * 16, start->y * 16 - 16};
  OwFortTick(&s, 1);
  for (int x = g->a - 1; x <= g->b + 1; x++) {
    bool bridge = x >= g->a && x <= g->b;
    CHECK(OwFortCell(&s, kFortCastle, x, g->c - 1) && OwFortCell(&s, kFortCastle, x, g->c) == !bridge);
    CHECK(OwFortLava(&s, kFortCastle, kRoom, x) == (bridge ? 16 * g->c : kFortDry));
  }
  CHECK(OwFortCell(&s, kFortCastle, door->x, door->y));
  s.use[0].channels |= 1 << g->channel;
  CHECK(!OwFortCell(&s, kFortCastle, door->x, door->y));
}

static void Tide(void) {
  static OwForts s, copy;
  const OwFortDef *d = OwFortDefAt(6);
  for (int room = 1; room <= 6; room++) {
    const OwFortRoom *r = &d->room[room - 1];
    const OwFortPart *start = Part(6, room, kFortStart);
    int past = room == 6 ? start->x : r->start, rows = r->off - r->on;
    CHECK(r->rate && (start->y + 1) <= r->on && r->end > r->off);
    s = (OwForts){0}, s.save[6].finished = (1 << (room - 1)) - 1;
    s.man[0] = (OwFortMan){7, room, 1, 0, start->x * 16, 0};
    for (int i = 0; i < 500; i++) OwFortTick(&s, 1), Settled(&s);
    OwFortUse fresh = s.use[0];
    CHECK(Lava(&s, room) == 16 * r->off && OwFortLavaLeft(&s, 6, room) == -1);  // It waits for them.
    for (int round = 0; round < 2; round++) {
      s.man[0].x = past * 16;
      if (room == 6) OwFortTakeKey(&s, 6, 6, Part(6, 6, kFortChest), 0);
      int last = Lava(&s, room);
      for (int i = 1; i <= rows * r->rate; i++) {
        OwFortTick(&s, 1), Settled(&s);
        int now = Lava(&s, room);
        CHECK(now <= last && last - now <= 1);
        last = now;
        if (i == r->rate - kFortLavaRise - 2) CHECK(now == 16 * r->off);  // A whole row's wait first.
        if (i == r->rate + 2) CHECK(now == 16 * (r->off - 1));
      }
      OwFortTick(&s, 1), Settled(&s);
      CHECK(Lava(&s, room) == 16 * r->on);
      if (round) break;
      // Whoever comes late stands dry, and once nobody is ahead of it any more it drains and starts over.
      s.man[1] = (OwFortMan){7, room, 1, 0, start->x * 16, 0};
      CHECK((start->y + 1) * 16 <= Lava(&s, room));
      OwFortTick(&s, 1), Settled(&s);
      CHECK(Lava(&s, room) == 16 * r->on);
      uint8_t bytes[kFortSaveBytes];
      OwFortPut(&s, bytes);
      CHECK(OwFortGet(&copy, bytes, kFortMax) && OwFortUseOf(&copy, 6, room)->timer[r->water - 1] == s.use[0].timer[r->water - 1] && Lava(&copy, room) == Lava(&s, room));
      s.man[0].x = start->x * 16, s.key[0] = 0;
      OwFortTick(&s, 1), Settled(&s);
      CHECK(Lava(&s, room) == 16 * r->on + kFortLavaDrain);
      for (int i = 0; i < 200; i++) OwFortTick(&s, 1), Settled(&s);
      s.man[1] = (OwFortMan){0};
      CHECK(Lava(&s, room) == 16 * r->off && s.use[0].channels == fresh.channels && !memcmp(s.use[0].push, fresh.push, sizeof(fresh.push)));
    }
    // Someone who stays ahead of it is dry, and the room starts over by itself after the rest.
    for (int i = 0; i < kFortLavaRest; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(Lava(&s, room) > 16 * r->on && !s.use[0].channels);
  }
  // A room that is finished stays dry, whoever comes.
  s = (OwForts){0}, s.save[6].finished = 0x3f;
  for (int room = 1; room <= 6; room++) {
    s.man[0] = (OwFortMan){7, room, 1, 0, d->room[room - 1].start * 16, 0};
    for (int i = 0; i < 400; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(Lava(&s, room) == 16 * d->room[room - 1].end);
  }
}

static void AgainCitadel(void) {
  static OwForts s;
  for (int room = 1; room <= 6; room++) {
    s = (OwForts){0}, s.man[0] = (OwFortMan){7, room, 1, 0, Part(6, room, kFortStart)->x * 16, 0}, s.save[6].finished = (1 << (room - 1)) - 1;
    OwFortTick(&s, 1), Settled(&s);
    OwFortUse fresh = s.use[0];
    if (room == 6) OwFortTakeKey(&s, 6, 6, Part(6, 6, kFortChest), 0);
    else s.man[0].x = OwFortDefAt(6)->room[room - 1].start * 16;
    if (room == 4) OwFortToggle(&s, 6, 4, Part(6, 4, kFortSwitch));
    if (room == 5) CHECK(OwFortMove(&s, 6, 5, 0, -1, 0, false));
    for (int i = 0; i < 300; i++) OwFortTick(&s, 1);
    CHECK(memcmp(&s.use[0], &fresh, sizeof(fresh)));
    s.man[0].room = 0;
    for (int i = 0; i <= kFortEmptyFrames; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(!OwFortUseOf(&s, 6, room));
    s.man[0].room = room, s.man[0].x = Part(6, room, kFortStart)->x * 16;
    OwFortTick(&s, 1), Settled(&s);
    CHECK(!memcmp(&s.use[0], &fresh, sizeof(fresh)) && !s.key[0]);
  }
}

static void Again(void) {
  static OwForts s, used;
  for (int room = 1; room <= 7; room++) {
    Enter(&s, room);
    OwFortUse fresh = s.use[0];
    const OwFortRoom *r = &OwFortDefAt(4)->room[room - 1];
    int x, y;
    for (const OwFortPart *p = OwFortDefAt(4)->parts + r->first, *end = p + r->count; p < end; p++) {
      OwFortToggle(&s, 4, room, p);
      if (p->kind == kFortOrder && p->c == 1) CHECK(OwFortEnter(&s, 4, room, p, &x, &y));
    }
    while (OwFortMove(&s, 4, room, 0, 0, 1, false)) {}
    for (int i = 0; i < 100; i++) OwFortTick(&s, 1);
    used = s;
    CHECK(used.use[0].channels && used.use[0].clock != fresh.clock && (room != 7 || used.use[0].push[0][1] != fresh.push[0][1]));
    s.man[0].room = 0;
    for (int i = 0; i <= kFortEmptyFrames; i++) OwFortTick(&s, 1), Settled(&s);
    CHECK(!OwFortUseOf(&s, 4, room));
    s.man[0].room = room;
    OwFortTick(&s, 1), Settled(&s);
    CHECK(!memcmp(&s.use[0], &fresh, sizeof(fresh)));
  }
}

int main(void) {
  for (seed = 1; seed <= 200; seed++) Place(), Spore(), Sunken(), Tower(), Manor(), Ruins(), Citadel(), Castle(), Old(), Village(), Houses();
  seed = 1234;
  Place(), Spore(), Sunken(), Tower(), Manor(), Ruins(), Citadel(), Castle();
  Rooms();
  Caps();
  Water();
  Clouds();
  Lamps();
  Again();
  Press();
  Gallery();
  AgainRuins();
  Guard();
  Tide();
  AgainCitadel();
  if (g_fail) { printf("%d failed\n", g_fail); return 1; }
  puts("ok");
  return 0;
}
