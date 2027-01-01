#include "ow_fort.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "ow_egg.h"
#include "ow_rng.h"
#include "ow_story.h"
#include "ow_village.h"
#include "ow_well.h"
#include "ow_world.h"
#include "ow_fort_data.h"

enum { kSheet = 10, kSheetTop = 15, kStart = 16 };  // The sheet's place in its rectangle; the world's start column.
enum { kFortCount = sizeof(kOwForts) / sizeof(kOwForts[0]) };

bool OwFortBossRoom(int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortBoss)
      return true;
  return false;
}

const OwFortPart *OwFortGateOf(int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortGate)
      return &kOwForts[f].parts[i];
  return NULL;
}

const OwFortPart *OwFortGuardOf(int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortGuard)
      return &kOwForts[f].parts[i];
  return NULL;
}

bool OwFortArenaGate(int f, int room) {
  for (int r = 1; r < room; r++)
    if (OwFortGateOf(f, r))
      return false;  // The castle's other gates only lead on, a section each.
  return OwFortGateOf(f, room) && !OwFortBossRoom(f, room) && (room == kOwForts[f].rooms || !OwFortBossRoom(f, room + 1));
}

bool OwFortHoused(int f) { return !OwFortArenaGate(f, kOwForts[f].rooms); }

int OwFortCount(void) { return OwWorldRules() & kOwNestAndWreck ? kFortCount : OwWorldRules() & kOwLookouts ? kFortNest : kFortLookout; }
const OwFortDef *OwFortDefAt(int f) { return &kOwForts[f]; }

// ---- Placement. One row per stronghold number: STRONGHOLDS.md section 3.1. Add the row with the room file.
static const struct { OwBiomeId biome; int min, max, top, side; bool stump, well, tower; const char *name, *news; } kPlace[] = {
  [1] = {kBiomeIdRootHollow, 150, 350, 165, 1, true, false, false, "Root fort", "Root key: things grow again."},
  [2] = {kBiomeIdMushroomGrotto, 300, 600, 215, -1, false, false, false, "Spore keep", "Spore key: comfort returns."},
  [3] = {kBiomeIdFloodedMaze, 500, 900, 265, 1, false, true, false, "Sunken fort", "Tide key: the water settles."},
  [4] = {kBiomeIdSky, 700, 0, 0, -1, false, false, true, "Cloud tower", "Sky key: the wind is back."},
  [5] = {kBiomeIdGhostCellar, 800, 1300, 330, 1, false, false, false, "Haunted manor", "Lantern key: kinder nights."},
  [6] = {kBiomeIdCastleRuins, 1100, 1700, 385, -1, false, false, false, "Old fortress", "Stone key: walls stand firm."},
  [7] = {kBiomeIdLavaCave, 1500, 2200, 388, 1, false, false, false, "Magma citadel", "Ember key: the hearths burn."},  // Right over the lava layer.
  [kOwCastle] = {kBiomeIdCount, 0, 0, 468, 0, false, false, false, "Bowser's castle", NULL},  // In the lava layer, whose looks it keeps.
  [kOwLookout] = {kBiomeIdCount, 700, 1800, 0, 1, false, false, false, "Lookout", NULL},
  [kOwWreck] = {kBiomeIdFloodedMaze, 500, 1800, 0, -1, false, false, false, "Wreck", NULL},
  [kOwNest] = {kBiomeIdSky, 500, 0, 0, 1, false, false, true, "Cloud nest", NULL},
  [kOwHouse] = {kBiomeIdCount, 400, 700, 0, 1, false, false, false, "Crooked house", NULL},  // Ghost houses, on the surface.
  [kOwHouse + 1] = {kBiomeIdCount, 1200, 2000, 0, -1, false, false, false, "Whisper hall", NULL},
  [kOwHouse + 2] = {kBiomeIdCount, 2500, 4000, 0, 1, false, false, false, "Hollow manor", NULL},
  [kOwHouse + 3] = {kBiomeIdCount, 3000, 5000, 0, -1, false, false, false, "Clockwork lodge", NULL},
  [kOwHouse + 4] = {kBiomeIdCount, 5000, 6500, 0, 1, false, false, false, "Last lantern house", NULL},
};

static bool Castle(const OwFortDef *d) { return d->number == kOwCastle; }
static bool Tower(int f) { return kPlace[kOwForts[f].number].tower; }
static bool Lot(int f) { return f >= kFortHouse && !Tower(f); }  // On the surface, on a lot of its own.
enum { kCastleYard = 7, kCastleStep = 32 };  // Rows of air over its first; how far its places are apart.

// Straight below the first village, with the apron under the village's edge. In a world where that place is taken, the nearest
// free one to either side.
static OwFortSite CastleCandidate(uint64_t seed, int i) {
  int x = OwNearestVillageStart(seed, kStart) - 3 + (i & 1 ? kCastleStep : -kCastleStep) * ((i + 1) / 2);
  return (OwFortSite){.x = x, .y = kPlace[kOwCastle].top, .left = x, .top = kPlace[kOwCastle].top, .biome = kBiomeIdCount, .stump = x - 5};
}

enum { kTowerGap = 12, kTowerTries = 10, kNestTries = 24, kStalkLeft = 13 };  // Air under the tower; candidates in one region, the nest's in all of it; the beanstalk's left edge.

// The nearest regions first, on its own side and then the other, each with places around its middle.
static OwFortSite TowerCandidate(uint64_t seed, int f, int side, int i, int start) {
  const OwFortDef *d = &kOwForts[f];
  int tries = f == kFortNest ? kNestTries : kTowerTries, k = i / tries, j = i % tries;
  int region = OwSurfaceRegion(seed, start) + (k & 1 ? -side : side) * (1 + k / 2);
  OwFortSite s = {.x = region * 600 + 300 + (j & 1 ? -24 : 24) * ((j + 1) / 2) - d->w / 2, .y = kOwWorld2H, .biome = kBiomeIdSky};
  for (int x = s.x - kStalkLeft; x < s.x + d->w; x++) {
    int top = OwSurface2(seed, x) - kTowerGap - d->h;
    s.y = top < s.y ? top : s.y;
  }
  s.left = s.x, s.top = s.y;
  s.stump = s.x - 5;
  return s;
}

// Sky all around, and no village under it.
static bool TowerFits(uint64_t seed, int f, const OwFortSite *s, int start) {
  int w = kOwForts[f].w, min = kPlace[kOwForts[f].number].min, left, middle = s->x + w / 2 - start;
  if (middle < min && middle > -min)
    return false;
  for (int x = s->x - kStalkLeft - 12; x < s->x + w + 12; x++)
    if (OwSurfaceBiome(seed, x) != kSurfaceSky || OwVillageSite(seed, x, &left))
      return false;
  return true;
}

// The stump never touches a village. It also avoids kingdom regions, with their giant mushrooms, while `picky`.
static bool StumpFits(uint64_t seed, int stump, bool picky) {
  int left;
  for (int d = -12; d <= 12; d++)
    if (OwVillageSite(seed, stump + d, &left) || (picky && OwSurfaceBiome(seed, stump + d) == kSurfaceKingdom))
      return false;
  return true;
}

static bool Known(int number) { return number > 0 && number < (int)(sizeof(kPlace) / sizeof(kPlace[0])); }
const char *OwFortName(int number) { return Known(number) ? kPlace[number].name : NULL; }
const char *OwFortNews(int number) { return Known(number) ? kPlace[number].news : NULL; }

// Memoize only pure results, as in ow_village.c. known: how many of the sites are. busy: a house is being placed, which asks for wells
// and the like, and those must not ask for houses in turn.
static OW_THREAD_LOCAL struct { OwFortSite site[kFortCount]; uint16_t place[kFortMax]; uint64_t seed; int known, width; bool busy; } g_sites;

static int Count(void) { return g_sites.busy ? kFortStory : OwFortCount(); }  // For loops over what stands in the world.

// ---- Ghost houses (ticket 088a).

// On the ground halfway between the highest and the lowest of its lot. The steps of 5 meet every column of the range once.
static OwFortSite HouseCandidate(uint64_t seed, int f, int i, int start) {
  const OwFortDef *d = &kOwForts[f];
  static const int ranges[kOwHouses][2] = {{300, 650}, {400, 900}, {800, 1270}, {1100, 1820}, {1390, 1910}};
  int n = d->number;
  bool scaled = OwIsHouse(n) && OwWorldRules() >= kOwBounded;
  int min = scaled ? ranges[n - kOwHouse][0] : kPlace[n].min;
  int max = scaled ? ranges[n - kOwHouse][1] : kPlace[n].max;
  if (scaled) {
    int width = OwWorldWidth(OwWorldRules());
    min = min * width / 4200;
    max = max * width / 4200;
  }
  int range = max - min + 1, side = (OwHash3(seed + 88, 0, 0) & 1 ? 1 : -1) * kPlace[n].side;
  // Search both sides for forest or plains, including the outer regions of small maps.
  if (OwIsSide(n)) {
    if (i & 1) side = -side;
    i /= 2;
  }
  int far = min + (int)((OwHash3(seed + 88, n, 0) % (uint32_t)range + 5 * i) % range), high = kOwWorld2H, low = 0;
  OwFortSite s = {.x = start + side * far - d->w / 2, .biome = kBiomeIdCount};
  for (int x = s.x - kLotYard; x < s.x + d->w + kLotYard; x++) {
    int y = OwSurface2(seed, x);
    high = y < high ? y : high, low = y > low ? y : low;
  }
  s.ground = (high + low) / 2, s.y = s.ground - kLotLegs - d->h + 1;
  s.left = s.x, s.top = s.y, s.stump = s.x - 5;
  return s;
}

// Nothing else in its lot, with some room around it; and whoever comes along gets up to it, or on, from both sides.
// `picky`: hardly any digging.
static bool HouseFits(uint64_t seed, int f, const OwFortSite *s, bool picky) {
  const OwFortDef *d = &kOwForts[f];
  int x0 = s->x - kLotYard, x1 = s->x + d->w + kLotYard - 1, left, x, y;
  if (f == kFortLookout || f == kFortWreck) {
    OwSurfaceFamily family = OwSurfaceBiome(seed, s->x + d->w / 2);
    if (f == kFortLookout && family != kSurfacePlains && family != kSurfaceForest) return false;
    for (int j = kFortHouse; j < f; j++)
      if (abs(g_sites.site[j].x - s->x) < 2 * (kLotYard + kLotRamp) + 60) return false;
  }
  if (x0 < kOwGen2MinCx * kOwChunk + 64 || x1 > kOwGen2MaxCx * kOwChunk - 64 || OwShaftNear(seed, (x0 + x1) / 2, (x1 - x0) / 2 + kLotRamp + 2))
    return false;
  for (int k = picky ? 4 : kLotRamp + 1; k <= kLotRamp + 1; k++)
    if (abs(OwSurface2(seed, x0 - k) - s->ground) > k || abs(OwSurface2(seed, x1 + k) - s->ground) > k)
      return false;
  for (x = x0; x <= x1; x++)
    if (abs(OwSurface2(seed, x) - s->ground) > (picky ? 5 : 12))
      return false;
  for (x = x0 - kLotRamp - 2; x <= x1 + kLotRamp + 2; x++)
    if (OwVillageSite(seed, x, &left))
      return false;
  for (int k = 0; k < f; k++) {
    const OwFortSite *o = &g_sites.site[k];
    if (kPlace[kOwForts[k].number].stump && o->stump > x0 - kLotRamp - 8 && o->stump < x1 + kLotRamp + 8)
      return false;
    if (f == kFortWreck && Tower(k) && o->x - kStalkLeft <= x1 + kLotRamp && o->x + kOwForts[k].w >= x0 - kLotRamp)
      return false;
    if (o->y - 20 < s->ground && o->x - kStalkLeft - 8 <= x1 && o->x + kOwForts[k].w + 8 >= x0)
      return false;
  }
  for (int r = OwSurfaceRegion(seed, x0 - kLotRamp - 2); r <= OwSurfaceRegion(seed, x1 + kLotRamp + 2); r++) {
    int well = OwWellInRegion(seed, r);
    if (well >= x0 - kLotRamp - 2 && well <= x1 + kLotRamp + 2)
      return false;
  }
  return !OwEggChest(seed, &x, &y) || x < x0 - kLotRamp || x > x1 + kLotRamp;
}

// The cloud nest: nothing but ground where its beanstalk stands. The strongholds' rectangles are looked at in Fits.
static bool NestFits(uint64_t seed, int f, const OwFortSite *s) {
  int x0 = s->x - kStalkLeft - 3, x1 = s->x - kFortApron + 2, x, y;
  if (x0 < kOwGen2MinCx * kOwChunk + 64 || s->x + kOwForts[f].w > kOwGen2MaxCx * kOwChunk - 64 || OwShaftNear(seed, (x0 + x1) / 2, (x1 - x0) / 2 + 2))
    return false;
  for (int k = 0; k < f; k++)
    if (kPlace[kOwForts[k].number].stump && abs(g_sites.site[k].stump - s->stump) < 24)
      return false;
  for (int r = OwSurfaceRegion(seed, x0); r <= OwSurfaceRegion(seed, x1); r++) {
    int well = OwWellInRegion(seed, r);
    if (well >= x0 - 4 && well <= x1 + 4)
      return false;
  }
  return !OwEggChest(seed, &x, &y) || x < x0 || x > x1;
}

int OwFortHouseAt(uint64_t seed, int x, int y, int *sx, int *sy) {
  for (int f = kFortHouse; f < Count(); f++) {
    if (!Lot(f)) continue;
    const OwFortSite *s = OwFortSiteAt(seed, f);
    *sx = x - s->x, *sy = y - s->y;
    if (*sx >= -kLotYard && *sx < kOwForts[f].w + kLotYard && *sy >= -kLotRoof && *sy < kOwForts[f].h + kLotLegs)
      return f + 1;
  }
  return 0;
}

int OwFortHouseNear(uint64_t seed, int x, int d) {
  for (int f = kFortHouse; f < Count(); f++) {
    if (!Lot(f)) continue;
    const OwFortSite *s = OwFortSiteAt(seed, f);
    if (x >= s->x - kLotYard - d && x < s->x + kOwForts[f].w + kLotYard + d)
      return f + 1;
  }
  return 0;
}

// The lot around the sheet and the porch; -1 where the ground stays as it is. A step on the left leads up to the porch, and the
// ground beside the lot leads up or down to it, a row a column.
static int HouseTile(uint64_t seed, const OwFortSite *s, const OwFortDef *d, int x, int y, int now) {
  int sx = x - s->x, sy = y - s->y, surf = OwSurface2(seed, x), out = sx < 0 ? -kLotYard - sx : sx - d->w - kLotYard + 1, ground = s->ground;
  if (out > kLotRamp || sy < -kLotRoof)
    return -1;
  if (out > 0) {
    ground = surf < s->ground - out ? s->ground - out : surf > s->ground + out ? s->ground + out : surf;
    if (ground == surf || (y < ground && ground < surf))
      return -1;
  }
  int low = (surf > ground ? surf : ground) + 3;
  if (y < ground)
    return y == s->ground - 2 && sx >= -kFortApron - 3 && sx < -kFortApron ? kMatLedge : kMatAir;
  if (y > low)
    return y == low + 1 && now == kMatGrass ? kMatDirt : -1;
  OwGenVariant v = OwColumnVariant(seed, x);
  if (y == ground)
    return v == kVariantDesert ? kMatSand : v == kVariantSnow ? kMatSnow : kMatGrass;
  return v == kVariantDesert ? kMatSand : kMatDirt;
}

// What candidate i's distances are counted from.
static int Start(uint64_t seed, int i) {
  if (OwWorldRules() >= kOwBounded) return kOwWorldCenter;
  return i < kFortPlaces ? kStart : OwNearestVillageStart(seed, kStart);
}

// Candidate i: this side, the other side, then this side in a kingdom region: at most 80 of 600 columns are a village there.
static OwFortSite Candidate(uint64_t seed, int f, int i) {
  int n = kOwForts[f].number, start = Start(seed, i);
  i %= kFortPlaces;
  if (Lot(f))
    return HouseCandidate(seed, f, i, start);
  if (n == kOwCastle)
    return CastleCandidate(seed, i);
  int side = (OwHash3(seed + 82, 0, 0) & 1 ? 1 : -1) * kPlace[n].side;
  if (kPlace[n].tower)
    return TowerCandidate(seed, f, side, i, start);
  // Keep the first dungeons close, with more room between later ones on wider maps.
  int d = kPlace[n].min + (int)(OwHash3(seed + 82, n, i) % (uint32_t)(kPlace[n].max - kPlace[n].min + 1));
  if (OwWorldRules() >= kOwBounded) {
    int width = OwWorldWidth(OwWorldRules());
    d = n <= 2 ? d * 3 / 4 : d * width / 5600;
  }
  OwFortSite s = {.left = start + (i / 200 == 1 ? -side : side) * d - kOwBiomePocketW / 2, .top = kPlace[n].top, .biome = kPlace[n].biome};
  s.x = s.left + kSheet, s.y = s.top + kSheetTop;
  s.stump = s.x - 5;
  return s;
}

// The strongholds before it stand already: their rectangles must not meet.
static bool Fits(uint64_t seed, int f, int i, const OwFortSite *s) {
  if (Castle(&kOwForts[f]))  // Below them all.
    return s->x - kFortApron >= kOwGen2MinCx * kOwChunk && s->x + kOwForts[f].w <= kOwGen2MaxCx * kOwChunk;
  if (Lot(f))
    return HouseFits(seed, f, s, i % kFortPlaces < 400);
  for (int k = 0; k < f; k++) {
    const OwFortSite *o = &g_sites.site[k];
    if (s->left < o->left + kOwBiomePocketW && o->left < s->left + kOwBiomePocketW &&
        s->top < o->top + kOwBiomePocketH && o->top < s->top + kOwBiomePocketH)
      return false;
  }
  if (Tower(f))
    return TowerFits(seed, f, s, Start(seed, i)) && (f != kFortNest || NestFits(seed, f, s));
  return !kPlace[kOwForts[f].number].stump || StumpFits(seed, s->stump, i % kFortPlaces < 400);
}

const OwFortSite *OwFortSiteAt(uint64_t seed, int f) {
  if (g_sites.seed != seed || g_sites.width != OwWorldWidth(OwWorldRules()))
    g_sites.seed = seed, g_sites.width = OwWorldWidth(OwWorldRules()), g_sites.known = 0;
  while (g_sites.known <= f) {
    int k = g_sites.known, i = g_sites.place[k] - 1;
    OwFortSite *s = &g_sites.site[k];
    bool was = g_sites.busy;
    g_sites.busy |= k >= kFortHouse;
    if (i >= 0)
      *s = Candidate(seed, k, i);
    for (i = i < 0 ? 0 : kFortPlaces; i < kFortPlaces; i++)
      if (*s = Candidate(seed, k, i), Fits(seed, k, i, s))
        break;
    if (!Lot(k))
      s->ground = OwSurface2(seed, s->stump);
    g_sites.busy = was;
    g_sites.known = k + 1;
  }
  return &g_sites.site[f];
}

bool OwFortSetPlaces(const uint16_t place[kFortMax]) {
  if (!memcmp(g_sites.place, place, sizeof(g_sites.place)))
    return false;
  memcpy(g_sites.place, place, sizeof(g_sites.place));
  g_sites.known = 0;
  return true;
}

static int Floor(int v, int step) { return v / step * step - (v % step < 0 ? step : 0); }

int OwFortChoose(uint64_t seed, int f, int (*edits)(int x0, int y0, int x1, int y1), bool village) {
  int best = 0, least = 0, first = village ? kFortPlaces : 0;
  if (f)
    OwFortSiteAt(seed, f - 1);  // The ones before it are in g_sites.
  g_sites.busy = f >= kFortHouse;
  for (int i = first; i < first + kFortPlaces; i++) {
    OwFortSite s = Candidate(seed, f, i);
    if (!Fits(seed, f, i, &s))
      continue;
    // Its rectangle also takes the biome from every pocket cell it touches (OwPocketOrigin).
    int x0 = Floor(s.left, kOwBiomePocketW), y0 = Floor(s.top, kOwBiomePocketH), n = 0;
    if (edits)
      n = edits(x0, y0, Floor(s.left + kOwBiomePocketW - 1, kOwBiomePocketW) + kOwBiomePocketW - 1,
                Floor(s.top + kOwBiomePocketH - 1, kOwBiomePocketH) + kOwBiomePocketH - 1);
    if (edits && Tower(f))
      n = edits(s.x - kStalkLeft, s.y, s.x + kOwForts[f].w - 1, s.y + kOwForts[f].h + kTowerGap);
    if (edits && Castle(&kOwForts[f]))
      n = edits(s.x - kFortApron, s.y - kCastleYard, s.x + kOwForts[f].w - 1, s.y + kOwForts[f].h - 1);
    if (edits && Lot(f))
      n = edits(s.x - kLotYard - kLotRamp, s.y - kLotRoof, s.x + kOwForts[f].w + kLotYard + kLotRamp - 1, s.ground + 4);
    if (edits && kPlace[kOwForts[f].number].stump)
      n += edits(s.stump - 6, OwSurface2(seed, s.stump) - 12, s.stump + 6, y0 - 1);
    if (!best || n < least)
      best = i + 1, least = n;
    if (!least)
      break;
  }
  g_sites.busy = false;
  return best ? best : first + 1;
}

const OwFortSite *OwFortRect(uint64_t seed, int x, int y) {
  for (int f = 0; f < kFortStory; f++) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    if (!kPlace[kOwForts[f].number].tower && !Castle(&kOwForts[f]) && (unsigned)(x - s->left) < kOwBiomePocketW && (unsigned)(y - s->top) < kOwBiomePocketH)
      return s;
  }
  return NULL;
}

// The apron with its floor and ceiling: five rows of air end at the entrance.
static bool OnApron(const OwFortDef *d, int sx, int sy) {
  return sx < 0 && sx >= -kFortApron && sy >= d->entry - 5 && sy <= d->entry + 1;
}

// A sunken stronghold's apron is a well with its rim over the lake, and one ledge to climb out by (ticket 086b).
static int ApronTile(const OwFortDef *d, int sx, int sy) {
  if (sy == d->entry + 1)
    return kMatCastleStone;
  if (Castle(d))  // Open above, with a low wall towards the lava.
    return sx == -kFortApron && sy == d->entry ? kMatCastleStone : kMatAir;
  if (kPlace[d->number].well) {
    if (sx == -kFortApron || (sx == -1 && sy < d->entry - 1))
      return kMatCastleStone;
    return sy == d->entry - 2 && sx <= -6 ? kMatLedge : kMatAir;
  }
  if ((kPlace[d->number].biome == kBiomeIdGhostCellar || kPlace[d->number].biome == kBiomeIdCastleRuins || kPlace[d->number].biome == kBiomeIdLavaCave) && sx >= -5 && (sy == d->entry - 5 || sy == d->entry - 2))
    return sx < -2 ? kMatLedge : kMatAir;  // A gap to the cellar or the hall above, and a step up to it.
  return sy == d->entry - 5 && !kPlace[d->number].tower ? kMatCastleStone : kMatAir;
}

// A beanstalk up to the tower's apron, with a cap every 3 rows; -1 elsewhere. Nothing but a pipe stays in its way.
static int StalkTile(uint64_t seed, const OwFortDef *d, int x, int sx, int sy, int y, int now) {
  int down = sy - d->entry - 1;
  if (sx < -kStalkLeft || sx >= -kFortApron || down < -5 || now == kMatPipe || y >= OwSurface2(seed, x))
    return -1;
  if (down >= 0 && down % 3 == 0 && (down ? sx < -10 : true))
    return kMatCap;
  if (down > 0 && sx == -10)
    return kMatStalk;
  return kMatAir;
}

int OwFortBeanstalk(uint64_t seed, int x, int y) {
  for (int f = 0; f < Count(); f++) {
    if (!Tower(f)) continue;
    const OwFortSite *s = OwFortSiteAt(seed, f);
    if (x < s->x - kStalkLeft || x >= s->x - kFortApron || y < s->y + kOwForts[f].entry)
      continue;
    int t = StalkTile(seed, &kOwForts[f], x, x - s->x, y - s->y, y, kMatAir);
    return t == kMatStalk ? 1 : t == kMatCap ? 2 + x - s->x + kStalkLeft : 0;
  }
  return 0;
}

// The air over the well, open to the cavern over the lake.
static bool OverWell(const OwFortDef *d, int sx, int sy) {
  return kPlace[d->number].well && sx >= -kFortApron && sx < 8 && sy >= d->entry - 9 && sy < d->entry - 5;
}

// The way up from the manor's apron, and its roof: one tier of the cellar without walls and with a hole
// from the tier above in every bay, through whatever the cavern's rim is there.
static bool OverManor(const OwFortDef *d, int sx, int sy) {
  return kPlace[d->number].biome == kBiomeIdGhostCellar && sx >= -5 && sy >= d->entry - (sx % 26 < 3 ? 14 : 13) && sy < (sx < 0 ? d->entry - 5 : d->entry - 9) && sx < d->w;
}

// The way up from the citadel's apron, and a walk along its roof under the lava cave.
static bool OverCitadel(const OwFortDef *d, int sx, int sy) {
  return kPlace[d->number].biome == kBiomeIdLavaCave && sx >= -5 && sx < d->w && sy >= -4 && sy < (sx < 0 ? d->entry - 5 : 0);
}

// The cavern's air over the castle's apron: whoever digs down to it lands on it.
static bool OverCastle(const OwFortDef *d, int sx, int sy) {
  return Castle(d) && sx < 0 && sx >= -kFortApron && sy >= -kCastleYard && sy < d->entry - 5;
}

// The way up from the ruins' apron: to the walk over the roof, and through one hole in the hall above. Its lava pit is walled
// off. Returns the tile, or -1.
static int RuinTile(const OwFortDef *d, int sx, int sy, int now) {
  int up = d->entry - sy;
  if (kPlace[d->number].biome != kBiomeIdCastleRuins || sx < -5 || sx > 7 || up < (sx < 0 ? 6 : 9) || up > 18)
    return -1;
  if (up < 12 || up > 14)
    return sx >= 2 && sx <= 4 && up == 11 ? kMatLedge : kMatAir;
  return sx >= 1 && sx <= 5 ? kMatAir : sx > 5 || now == kMatLava ? kMatStone : now;
}

int OwFortAt(uint64_t seed, int x, int y, int *sx, int *sy) {
  for (int f = 0; f < Count(); f++) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    const OwFortDef *d = &kOwForts[f];
    *sx = x - s->x, *sy = y - s->y;
    if (OnApron(d, *sx, *sy) || ((unsigned)*sx < d->w && (unsigned)*sy < d->h))
      return f + 1;
  }
  return 0;
}

enum { kStumpWall = 4, kStumpHigh = 7 };  // Half the stump's width, and its height over the ground.

static int ShaftBottom(const OwFortSite *s, const OwFortDef *d) { return s->y + d->entry - 6; }  // Above the apron's ceiling.

bool OwFortShaft(uint64_t seed, int x, int y) {
  for (int f = 0; f < kFortStory; f++) {
    if (!kPlace[kOwForts[f].number].stump)
      continue;
    const OwFortSite *s = OwFortSiteAt(seed, f);
    int dx = x < s->stump ? s->stump - x : x - s->stump;
    if (y < s->ground ? dx <= kStumpWall && y >= s->ground - kStumpHigh - 1 : dx <= 3 && y <= ShaftBottom(s, &kOwForts[f]))
      return true;
  }
  return false;
}

// The stump, its shaft down to the apron, and level ground around it; -1 elsewhere.
static int StumpTile(uint64_t seed, const OwFortSite *s, const OwFortDef *d, int x, int y) {
  int dx = x - s->stump, side = dx < 0 ? -dx : dx, up = s->ground - y, floor = s->y + d->entry + 1;
  // A ledge every 3 rows from the apron's floor, left and right in turn, and one at ground level on the other side.
  if (side <= 2 && y >= s->ground && y < floor - 1) {
    int k = (floor - y) / 3, left = k & 1;
    bool ledge = (floor - y) % 3 == 0;
    if (y == s->ground)
      ledge = true, left = !((floor - y - 1) / 3 & 1);
    if (ledge && (left ? dx <= 0 : dx >= 0))
      return kMatLedge;
    return y <= ShaftBottom(s, d) ? kMatBackWall : kMatAir;
  }
  if (up <= 0) {
    if (side == 3 && y <= ShaftBottom(s, d))
      return kMatPlank;
    int surf = OwSurface2(seed, x);
    if (side > 6 || y > (surf > s->ground ? surf : s->ground) + 3)
      return -1;
    if (side < 3)
      return -1;
    OwGenVariant v = OwColumnVariant(seed, x);
    if (!up && side > 3)
      return v == kVariantDesert ? kMatSand : v == kVariantSnow ? kMatSnow : kMatGrass;
    return v == kVariantDesert ? kMatSand : kMatDirt;
  }
  if (side > 6 || up > 12)
    return -1;
  if (side > kStumpWall || up > kStumpHigh + 1 || (up == kStumpHigh + 1 && side != 4 && dx != 3))
    return kMatAir;
  if (side <= 2)
    return up < kStumpHigh ? kMatBackWall : kMatAir;
  return up <= 3 ? kMatBackWall : kMatPlank;  // Doorways on both sides.
}

// A gate that keeps players out by itself: the way out of the boss's room, and the one to a boss in an arena zone.
static bool ShutGate(int f, int room) { return OwFortBossRoom(f, room) || OwFortArenaGate(f, room); }
// The castle's is a picture on the wall, too wide to stand in the way.
static bool SolidGate(int f, int room) { return ShutGate(f, room) && !Castle(&kOwForts[f]); }

void OwFortChunk(uint64_t seed, int cx, int cy, bool houses, uint8_t out[kOwChunk][kOwChunk]) {
  int x0 = cx * kOwChunk, y0 = cy * kOwChunk;
  for (int f = 0; f < (houses ? OwFortCount() : kFortStory); f++) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    const OwFortDef *d = &kOwForts[f];
    bool stump = kPlace[d->number].stump;
    bool house = Lot(f);
    if (house ? x0 >= s->x + d->w + kLotYard + kLotRamp || x0 + kOwChunk <= s->x - kLotYard - kLotRamp || y0 > s->ground + 20 || y0 + kOwChunk <= s->y - kLotRoof :
        x0 > s->x + d->w || x0 + kOwChunk <= s->x - kStalkLeft || y0 > s->y + d->h + (kPlace[d->number].tower ? 2 * kOwChunk : 0) ||
        y0 + kOwChunk <= (stump ? s->ground - 12 : s->y - 10))
      continue;
    for (int r = 0; r < kOwChunk; r++)
      for (int c = 0; c < kOwChunk; c++) {
        int x = x0 + c, y = y0 + r, sx = x - s->x, sy = y - s->y, t = -1;
        if ((unsigned)sx < d->w && (unsigned)sy < d->h) {
          char c = d->map[sy][sx];
          t = c == '#' ? kMatCastleStone : c == 'o' ? kMatCoin : c == '?' ? kMatCoinBlock : kMatAir;
          for (int i = 0; t == kMatAir && i < d->room[d->rooms - 1].first + d->room[d->rooms - 1].count; i++) {
            const OwFortPart *p = &d->parts[i];
            bool two = p->kind == kFortDoor || p->kind == kFortLock;
            two |= p->kind == kFortGate && SolidGate(f, OwFortRoomAt(f, p->x, p->y));
            bool solid = two || p->kind == kFortSwitch || p->kind == kFortPush || p->kind == kFortCap || p->kind == kFortShy || (p->kind == kFortBeat && p->c % p->a < p->b);
            if (solid && p->x == sx && (p->y == sy || (two && p->y == sy + 1)))
              t = kMatCastleStone;
          }
          for (int i = 0; t == kMatAir && i < d->rooms; i++) {
            const OwFortRoom *w = &d->room[i];
            if (w->water && !w->rate && sy >= w->off && (unsigned)(sx - w->x) < w->w && (unsigned)(sy - w->y) < w->h)
              t = kMatWater;
          }
        } else if (stump && y < s->y + d->entry + 1) {
          t = StumpTile(seed, s, d, x, y);
        }
        if (t < 0 && OnApron(d, sx, sy))
          t = ApronTile(d, sx, sy);
        if (t < 0 && house) {
          if ((t = HouseTile(seed, s, d, x, y, out[r][c])) >= 0)
            out[r][c] = t;
          continue;
        }
        if (t < 0 && kPlace[d->number].tower)
          t = StalkTile(seed, d, x, sx, sy, y, out[r][c]);
        if (t < 0 && OverManor(d, sx, sy) && (sx < 0 || sy == d->entry - 14 || out[r][c] == kMatStone))
          t = sx < -2 && sy == d->entry - 7 ? kMatLedge : kMatAir;
        if (t < 0 && (OverCitadel(d, sx, sy) || OverCastle(d, sx, sy)))
          t = kMatAir;
        if (t < 0)
          t = RuinTile(d, sx, sy, out[r][c]);
        if (t < 0 && OverWell(d, sx, sy))
          t = kMatAir;
        if (t < 0 && out[r][c] == kMatDirt && OverWell(d, sx, sy - 1))
          t = kMatGrass;
        if (t < 0 && out[r][c] == kMatGrass && (OnApron(d, sx, sy - 1) || ((unsigned)sx < d->w && sy == d->h)))
          t = kMatDirt;  // Covered dirt reads back from the level table as dirt (ow_level.c).
        if (t >= 0)
          out[r][c] = t;
      }
  }
}

// ---- State.

int OwFortRoomAt(int f, int sx, int sy) {
  const OwFortDef *d = &kOwForts[f];
  for (int r = 0; r < d->rooms; r++)
    if ((unsigned)(sx - d->room[r].x) < d->room[r].w && (unsigned)(sy - d->room[r].y) < d->room[r].h)
      return r + 1;
  return OnApron(d, sx, sy) ? 0 : -1;
}

static OwFortUse *Use(OwForts *s, int f, int room) {
  for (int i = 0; i < kFortUses; i++)
    if (s->use[i].fort == f + 1 && s->use[i].room == room)
      return &s->use[i];
  return NULL;
}

const OwFortUse *OwFortUseOf(const OwForts *s, int f, int room) { return Use((OwForts *)s, f, room); }

static int PartHeight(const OwFortPart *p) {
  return p->kind == kFortDoor || p->kind == kFortLock || p->kind == kFortGate || p->kind == kFortHatch || p->kind == kFortOrder ? 2 : 1;
}

const OwFortPart *OwFortPartAt(const OwForts *s, int f, int sx, int sy, int *push) {
  int room = OwFortRoomAt(f, sx, sy), n = 0;
  if (room < 1)
    return NULL;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  const OwFortUse *u = OwFortUseOf(s, f, room);
  const OwFortPart *found = NULL;
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    int x = p->x, y = p->y;
    if (p->kind == kFortEnemy || p->kind == kFortBoss || p->kind == kFortLift || p->kind == kFortStart || p->kind == kFortRing || p->kind == kFortCrusher || p->kind == kFortGuard || OwFortHost(p->kind))
      continue;
    if (p->kind == kFortChest && p->c == 1) {
      if (sx == (u && !u->closing ? u->push[0][0] : x) && sy == (u && !u->closing ? u->push[0][1] : y))
        found = p;
    } else if (p->kind == kFortPush) {
      if (OwFortDone(s, f, room))
        x = p->a, y = p->b;
      else if (u)
        x = u->push[n][0], y = u->push[n][1];
      if (x == sx && y == sy) {  // A block in the way of nothing: it hides whatever part shares its cell.
        *push = n;
        return p;
      }
      n++;
    } else if (p->kind == kFortRaft) {
      if ((unsigned)(sx - x) < kFortRaftWide && sy == OwFortLevelRow(OwFortRaftTop(s, f, room, p)))
        found = p;
    } else if (x == sx && sy <= y && sy > y - PartHeight(p)) {
      found = p;
    }
  }
  return found;
}

bool OwFortOn(const OwForts *s, int f, int room, int channel) {
  const OwFortUse *u = OwFortUseOf(s, f, room);
  return u && !OwFortDone(s, f, room) && u->channels >> channel & 1;
}

bool OwFortBurns(const OwForts *s, int f, int room, const OwFortPart *lamp) {
  return lamp->channel == kFortTorch ? s->save[f].locks >> lamp->b & 1 : OwFortOn(s, f, room, lamp->channel);
}

static bool AllBurn(const OwForts *s, int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortLamp && kOwForts[f].parts[i].channel == kFortTorch && !OwFortBurns(s, f, room, &kOwForts[f].parts[i]))
      return false;
  return true;
}

bool OwFortPartSolid(const OwForts *s, int f, int room, const OwFortPart *p) {
  bool done = OwFortDone(s, f, room), on = p->kind == kFortDoor && p->channel == kFortTorch ? AllBurn(s, f, room) : OwFortOn(s, f, room, p->channel);
  switch (p->kind) {
  case kFortSwitch: case kFortPush: case kFortCap: return true;
  case kFortDoor: return !done && !(on && (!p->b || OwFortOn(s, f, room, p->b - 1)));
  case kFortShy: return done ? p->a : !OwFortLit(s, f, room, p->x, p->y);
  case kFortGhost: return done ? p->a : OwFortLit(s, f, room, p->x, p->y);
  case kFortBlock: return done ? p->a : on;
  case kFortTimed: return done || on;
  case kFortBeat: return done ? !p->channel : OwFortBeatLeft(s, f, room, p);
  case kFortLock: return !done && !(s->save[f].locks >> p->b & 1);
  case kFortGate: return !done && SolidGate(f, room);  // The fight itself shuts and opens the way in.
  default: return false;  // Fixtures.
  }
}

int OwFortTile(const OwForts *s, int f, int sx, int sy) {
  const OwFortDef *d = &kOwForts[f];
  if (OnApron(d, sx, sy)) {
    if (kPlace[d->number].stump && sy == d->entry - 5 && sx >= -7 && sx <= -3)
      return kMatAir;  // Under the shaft.
    return ApronTile(d, sx, sy) == kMatCastleStone ? kMatCastleStone : kMatAir;
  }
  if (d->map[sy][sx] == '#')
    return kMatCastleStone;
  int push, room = OwFortRoomAt(f, sx, sy);
  const OwFortPart *p = OwFortPartAt(s, f, sx, sy, &push);
  return p && OwFortPartSolid(s, f, room, p) ? kMatCastleStone : sy >= OwFortLevelRow(OwFortLevel(s, f, room)) ? kMatWater : kMatAir;
}

// ---- Light, doors and ghosts.

bool OwFortLit(const OwForts *s, int f, int room, int sx, int sy) {
  if (OwFortDone(s, f, room))
    return true;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    int dx = p->x - sx, dy = p->y - sy;
    if (p->kind == kFortLamp && dx * dx + dy * dy <= kFortLight && OwFortBurns(s, f, room, p))
      return true;
  }
  return false;
}

bool OwFortEnter(OwForts *s, int f, int room, const OwFortPart *p, int *x, int *y) {
  OwFortUse *u = Use(s, f, room);
  bool done = OwFortDone(s, f, room);
  *x = p->a, *y = p->b;
  if (p->kind == kFortHatch)
    return p->c || !done;
  if (p->kind != kFortOrder || (!done && (!u || u->closing)))
    return false;
  bool turn = done || u->channels == (1 << (p->c - 1)) - 1;
  if (!done)
    u->channels = turn ? u->channels | 1 << (p->c - 1) : 0;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *t = &kOwForts[f].parts[i];
    if (done && t->kind == kFortOrder && t->c == 4)
      *x = t->a, *y = t->b;
    if (!turn && t->kind == kFortStart)
      *x = t->x, *y = t->y;
  }
  return true;
}

static int Sine(int angle) {  // 256 to the circle, -127..127.
  static const uint8_t quarter[17] = {0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127};
  int a = angle & 127, b = a > 64 ? 128 - a : a, v = b == 64 ? 127 : (quarter[b / 4] * (4 - b % 4) + quarter[b / 4 + 1] * (b % 4)) / 4;
  return angle & 128 ? -v : v;
}

bool OwFortRingBoo(const OwForts *s, int f, int room, const OwFortPart *p, int i, int *x, int *y) {
  const OwFortUse *u = OwFortUseOf(s, f, room);
  if (i >= kFortRingSize - p->b || !u || u->closing || OwFortDone(s, f, room))
    return false;
  int angle = (u->clock % (4 * p->c)) * 256 / (4 * p->c) + i * 256 / kFortRingSize;
  *x = (p->x + 1) * 16 + p->a * 16 * Sine(angle + 64) / 127, *y = (p->y + 1) * 16 + p->a * 16 * Sine(angle) / 127;
  return true;
}

bool OwFortHaunted(int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortEnemy && kOwForts[f].parts[i].a == 0x37)
      return true;
  return false;
}

// ---- Beats and lifts.

int OwFortBeatLeft(const OwForts *s, int f, int room, const OwFortPart *p) {
  const OwFortUse *u = OwFortUseOf(s, f, room);
  int t = ((u ? u->clock : 0) + p->c) % p->a;
  return t < p->b ? p->b - t : 0;
}

static int Travel(const OwFortPart *p) { return 16 * (abs(p->a - p->x) + abs(p->b - p->y)); }

static int Round(const OwFortPart *p) { return 2 * (kFortLiftWait + Travel(p)); }

// Its way from the first cell after t frames of a round.
static int Way(const OwFortPart *p, int t) {
  int d = Travel(p), back = Round(p) - 1 - t;
  return t < kFortLiftWait ? 0 : t < kFortLiftWait + d ? t - kFortLiftWait + 1 : back < d ? back : d;
}

int OwFortLiftAt(const OwForts *s, int f, int room, const OwFortPart *p, int *x, int *y) {
  const OwFortUse *u = OwFortUseOf(s, f, room);
  int t = !u ? 0 : p->channel < kFortChannels ? u->phase[p->channel] : u->clock % Round(p), way = Way(p, t), dx = (p->a > p->x) - (p->a < p->x), dy = (p->b > p->y) - (p->b < p->y);
  *x = p->x * 16 + dx * way, *y = p->y * 16 + dy * way;
  return t ? dx * (way - Way(p, t - 1)) : 0;
}

static bool HasLift(int f, int room) {  // Or a crusher.
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortLift || kOwForts[f].parts[i].kind == kFortCrusher)
      return true;
  return false;
}

static bool Empty(const OwForts *s, const OwFortUse *u) {
  for (int p = 0; p < kOwPlayers; p++)
    if (s->man[p].alive && s->man[p].fort == u->fort && s->man[p].room == u->room)
      return false;
  return true;
}

// A frame of the room's clock. A lift whose channel is off goes home first; in a finished room all of them run.
static void Beat(const OwForts *s, OwFortUse *u) {
  int f = u->fort - 1;
  const OwFortRoom *r = &kOwForts[f].room[u->room - 1];
  bool done = OwFortDone(s, f, u->room), moved[kFortChannels] = {0};
  u->clock = u->clock == 65519 ? 0 : u->clock + 1;  // The periods of beats and lifts divide 65520 (build.py).
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    if (p->kind == kFortBeat && !done && ((u->clock + p->c) % p->a == 0 || (u->clock + p->c) % p->a == p->b))
      u->dirty = 1;
    if (p->kind != kFortLift || p->channel >= kFortChannels || moved[p->channel])
      continue;
    moved[p->channel] = true;  // Lifts that share a channel share their round (build.py).
    uint16_t *t = &u->phase[p->channel];
    if (done || u->channels >> p->channel & 1)
      *t = (*t + 1) % Round(p);
    else
      *t = *t < kFortLiftWait || *t + 1 == Round(p) ? 0 : *t + 1;
  }
}

// ---- Crushers and plates.

int OwFortCrusherAt(const OwForts *s, int f, int room, const OwFortPart *p, int *act) {
  const OwFortUse *u = OwFortUseOf(s, f, room);
  bool done = OwFortDone(s, f, room);
  int top = (p->y + 1) * 16, way = (p->b - p->y) * 16, fall = way / 4, down = 0;
  // t: frames since it began to shake.
  int t = u && (done || !u->closing) ? (u->clock + p->c) % p->a - (p->a - kFortCrushShake - fall - kFortCrushRest - way) : -1;
  *act = t < 0 ? kFortCrushUp : t < kFortCrushShake ? kFortCrushWarn : t < kFortCrushShake + fall ? kFortCrushFall : kFortCrushDown;
  if (*act == kFortCrushFall)
    down = 4 * (t - kFortCrushShake + 1);
  if (*act == kFortCrushDown)
    down = t < kFortCrushShake + fall + kFortCrushRest ? way : way - (t - kFortCrushShake - fall - kFortCrushRest + 1);
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first, n = 0; i < r->first + r->count; i++) {
    const OwFortPart *b = &kOwForts[f].parts[i];
    if (b->kind != kFortPush)
      continue;
    int x = done || !u ? done ? b->a : b->x : u->push[n][0], y = 16 * (done || !u ? done ? b->b : b->y : u->push[n][1]);
    n++;
    if ((unsigned)(x - p->x) >= 2 || y < top || top + down < y)
      continue;
    if (top + down >= y + 4)
      *act = kFortCrushDown;
    down = y - top;
  }
  return top + down;
}

// The lower edge of the crusher over the column, or 0.
static int Crusher(const OwForts *s, int f, int room, int x) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first, act; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortCrusher && (unsigned)(x - kOwForts[f].parts[i].x) < 2)
      return OwFortCrusherAt(s, f, room, &kOwForts[f].parts[i], &act);
  return 0;
}

bool OwFortWeigh(OwForts *s, int f, int room, bool (*rests)(int f, int sx, int sy)) {
  OwFortUse *u = Use(s, f, room);
  if (!u || u->closing || OwFortDone(s, f, room))
    return false;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  uint8_t plates = 0, on = 0;
  for (int i = r->first, push; i < r->first + r->count; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    if (p->kind != kFortPlate)
      continue;
    plates |= 1u << p->channel;
    if (OwFortPartAt(s, f, p->x, p->y, &push)->kind == kFortPush || rests(f, p->x, p->y))
      on |= 1u << p->channel, u->timer[p->channel] = 60 * p->a;
    else if (u->timer[p->channel])
      on |= 1u << p->channel;
  }
  on |= u->channels & ~plates;
  if (on == u->channels)
    return false;
  u->channels = on, u->dirty = 1;
  return true;
}

// ---- Water.

static int Surface(const OwForts *s, int f, int room) {  // Water or lava.
  const OwFortRoom *r = room > 0 ? &kOwForts[f].room[room - 1] : NULL;
  if (!r || !r->water)
    return kFortDry;
  const OwFortUse *u = OwFortUseOf(s, f, room);
  return u ? u->level : 16 * (OwFortDone(s, f, room) ? r->end : r->off);
}

int OwFortLevel(const OwForts *s, int f, int room) {
  return room > 0 && kOwForts[f].room[room - 1].rate ? kFortDry : Surface(s, f, room);
}

int OwFortRaftTop(const OwForts *s, int f, int room, const OwFortPart *raft) {
  int level = OwFortLevel(s, f, room);
  return level < raft->y * 16 ? level : raft->y * 16;
}

int OwFortRaftUnder(const OwForts *s, int f, int room, int x, int feet, int *dx) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  const OwFortUse *u = OwFortUseOf(s, f, room);
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    if (p->kind == kFortCrusher && x + 11 >= p->x * 16 && x + 4 < (p->x + 2) * 16) {
      int act, y = OwFortCrusherAt(s, f, room, p, &act) - 32;
      if (feet >= y - 2 && feet < y + 8)
        return y;
    }
    if (p->kind == kFortLift) {
      int left, y, step = OwFortLiftAt(s, f, room, p, &left, &y);
      if (x + 11 >= left && x + 4 < left + kFortRaftWide * 16 && feet >= y - 2 && feet < y + 8) {
        *dx = step;
        return y;
      }
    }
    if (p->kind != kFortRaft)
      continue;
    int top = OwFortRaftTop(s, f, room, p);
    for (int k = 0; u && k < kFortPushes; k++) {  // A push block on it lifts whoever stands on the block.
      int col = u->push[k][0];
      if ((unsigned)(col - p->x) < kFortRaftWide && u->push[k][1] == OwFortLevelRow(top) - 1 && x + 11 >= col * 16 && x + 4 < (col + 1) * 16 &&
          feet >= top - 18 && feet < top - 8)
        return top - 16;
    }
    if (x + 11 >= p->x * 16 && x + 4 < (p->x + kFortRaftWide) * 16 && feet >= top - 2 && feet < top + 8)
      return top;
  }
  return -1;
}

static int Goal(const OwForts *s, int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  return 16 * (OwFortDone(s, f, room) ? r->end : OwFortOn(s, f, room, r->water - 1) ? r->on : r->off);
}

void OwFortFlow(OwForts *s, int f, int room, bool (*body)(int f, int sx, int sy)) {
  OwFortUse *u = Use(s, f, room);
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  if (!u || !r->water || r->rate || u->level == Goal(s, f, room))
    return;
  int was = u->level, next = was + (was < Goal(s, f, room) ? 1 : -1), push;
  uint8_t moved[kFortPushes][2];
  memcpy(moved, u->push, sizeof(moved));
  for (int i = r->first; i < r->first + r->count && !u->closing; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    if (p->kind != kFortRaft)
      continue;
    int from = OwFortLevelRow(OwFortRaftTop(s, f, room, p));
    u->level = next;
    int to = OwFortLevelRow(OwFortRaftTop(s, f, room, p));
    u->level = was;
    for (int k = 0; k < kFortPushes && from != to; k++) {
      if (u->push[k][1] != from - 1 || (unsigned)(u->push[k][0] - p->x) >= kFortRaftWide)
        continue;
      int x = u->push[k][0];
      const OwFortPart *in = OwFortPartAt(s, f, x, to - 1, &push);
      if (OwFortCell(s, f, x, to - 1) || (in && in != p) || body(f, x, to - 1))
        return;
      moved[k][1] = to - 1;
    }
  }
  memcpy(u->push, moved, sizeof(moved));
  u->level = next;
  u->dirty |= OwFortLevelRow(was) != OwFortLevelRow(next);
}

bool OwFortCapAwake(const OwForts *s, int f, int room, const OwFortPart *cap) {
  int push;
  for (int x = cap->x - cap->a, i = 0; i < 2; i++) {
    const OwFortPart *on = OwFortPartAt(s, f, x + i, cap->y - 1, &push);
    if (on && on->kind == kFortPush)
      return false;
  }
  return !cap->b || OwFortDone(s, f, room) || OwFortOn(s, f, room, cap->channel);
}

bool OwFortBounces(const OwForts *s, int f, int sx, int sy) {
  int push;
  const OwFortPart *p = OwFortPartAt(s, f, sx, sy, &push);
  return p && p->kind == kFortCap && OwFortCapAwake(s, f, OwFortRoomAt(f, sx, sy), p);
}

int OwFortStalk(int f, int sx, int sy) {
  const OwFortDef *d = &kOwForts[f];
  int room = OwFortRoomAt(f, sx, sy);
  if (room < 1)
    return 0;
  const OwFortRoom *r = &d->room[room - 1];
  for (int y = sy; y > r->y && d->map[y][sx] != '#'; y--)
    for (int i = r->first; i < r->first + r->count; i++)
      if (d->parts[i].kind == kFortCap && d->parts[i].x == sx && d->parts[i].y == y - 1)
        return 1 + d->parts[i].a;
  return 0;
}

// A plate has the lamp's channel: it burns under the weight, and a blow does nothing to it.
static bool Held(int f, int room, const OwFortPart *lamp) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortPlate && kOwForts[f].parts[i].channel == lamp->channel)
      return true;
  return false;
}

bool OwFortCanToggle(const OwForts *s, int f, int room, const OwFortPart *p) {
  const OwFortUse *u = OwFortUseOf(s, f, room);
  if (!u || u->closing) return false;
  if (p->kind == kFortLamp)
    return !Held(f, room, p) && (p->channel != kFortTorch || !OwFortBurns(s, f, room, p));
  return p->kind == kFortSwitch || (p->kind == kFortPortrait && p->a);
}

bool OwFortToggle(OwForts *s, int f, int room, const OwFortPart *p) {
  if (!OwFortCanToggle(s, f, room, p)) return false;
  OwFortUse *u = Use(s, f, room);
  if (p->kind == kFortLamp && p->channel == kFortTorch) {
    s->save[f].locks |= 1u << p->b, u->dirty = 1;
    return true;
  }
  if (p->kind == kFortLamp)
    u->channels &= ~(1u << p->channel);  // Hit while it burns, it starts over.
  u->channels ^= 1u << p->channel;
  u->timer[p->channel] = 0;
  u->dirty = 1;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *t = &kOwForts[f].parts[i];
    int seconds = t->kind == kFortTimed || t->kind == kFortDoor || t->kind == kFortLamp ? t->a : t->kind == kFortLift ? t->c : 0;
    if (seconds && t->channel == p->channel && u->channels >> p->channel & 1)
      u->timer[p->channel] = 60 * seconds;
  }
  return true;
}

bool OwFortKeyThere(const OwForts *s, int f, int room) {
  if (OwFortDone(s, f, room))
    return false;
  for (int p = 0; p < kOwPlayers; p++)
    if (s->key[p] == f + 1)
      return false;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortLock && !(s->save[f].locks >> kOwForts[f].parts[i].b & 1))
      return true;
  return false;
}

// The chest whose key has to be used in time, or NULL. *room: its room.
static const OwFortPart *Clock(int f, int *room) {
  const OwFortDef *d = &kOwForts[f];
  for (*room = 1; *room <= d->rooms; ++*room)
    for (int i = d->room[*room - 1].first, n = d->room[*room - 1].count; n--; i++)
      if (d->parts[i].kind == kFortChest && d->parts[i].c > 1)
        return &d->parts[i];
  return NULL;
}

int OwFortKeyLeft(const OwForts *s, int f) {
  int room;
  const OwFortPart *p = Clock(f, &room);
  const OwFortUse *u = p ? OwFortUseOf(s, f, room) : NULL;
  return u ? u->timer[p->channel] : 0;
}

static bool Late(const OwForts *s, int f) {
  int room;
  const OwFortPart *p = Clock(f, &room);
  return p && !OwFortOn(s, f, room, p->channel);
}

void OwFortTakeKey(OwForts *s, int f, int room, const OwFortPart *p, int player) {
  OwFortUse *u = Use(s, f, room);
  s->key[player] = f + 1;
  if (u && p->c > 1)
    u->channels |= 1u << p->channel, u->timer[p->channel] = 60 * p->c, u->dirty = 1;
}

// Everything in the room goes where it stays. False if that has to wait for a free entry.
static bool Finish(OwForts *s, int f, int room) {
  OwFortUse *u = Use(s, f, room);
  int level = Surface(s, f, room);  // The water still has to go where it stays.
  if (!u && !(u = Use(s, -1, 0)))
    return false;
  OwFortUse was = *u;
  *u = (OwFortUse){.fort = f + 1, .room = room, .closing = 1, .dirty = 1, .level = level, .clock = was.clock};
  memcpy(u->phase, was.phase, sizeof(u->phase));  // Whoever is still on a lift stays on it.
  s->save[f].finished |= 1u << (room - 1);
  return true;
}

bool OwFortUnlock(OwForts *s, int f, int room, const OwFortPart *p, int player) {
  if (p->kind != kFortLock || s->key[player] != f + 1 || !OwFortPartSolid(s, f, room, p))
    return false;
  s->key[player] = 0;
  s->save[f].locks |= 1u << p->b;
  OwFortUse *u = Use(s, f, room);
  if (u)
    u->dirty = 1;
  int in;
  if ((Clock(f, &in) && in == room) || kOwForts[f].room[room - 1].start == kFortKeyColumn)
    Finish(s, f, room);  // The clock stops: nothing shuts on whoever is behind.
  return true;
}

bool OwFortMove(OwForts *s, int f, int room, int i, int dx, int dy, bool blocked) {
  OwFortUse *u = Use(s, f, room);
  if (!u || u->closing || blocked || OwFortDone(s, f, room))
    return false;
  int x = u->push[i][0] + dx, y = u->push[i][1] + dy, push;
  // One that holds up a crusher stays, and none goes in over a crusher that is down.
  if (dx && (Crusher(s, f, room, x - dx) >= y * 16 || Crusher(s, f, room, x) > y * 16))
    return false;
  // A block stays in its room and never rests in another part's cell, solid or not. A key does fall through what the light took away.
  const OwFortPart *in = kOwForts[f].map[y][x] == '#' ? NULL : OwFortPartAt(s, f, x, y, &push);
  if (OwFortRoomAt(f, x, y) != room || kOwForts[f].map[y][x] == '?' || OwFortCell(s, f, x, y) || (in && in->kind != kFortShy && in->kind != kFortGhost && in->kind != kFortPlate))
    return false;
  u->push[i][0] = x, u->push[i][1] = y;
  u->dirty = 1;
  return true;
}

// The room as its file has it. The entry keeps its place, and its lava drains.
static void Fresh(OwFortUse *u, int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  int level = r->rate && u->fort == f + 1 && u->room == room ? u->level : 16 * r->off;
  *u = (OwFortUse){.fort = f + 1, .room = room, .dirty = 1, .level = level};
  int push = 0, enemies = 0;
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &kOwForts[f].parts[i];
    if (OwFortFalls(p))
      u->push[push][0] = p->x, u->push[push++][1] = p->y;
    enemies += p->kind == kFortEnemy;
  }
  u->enemies = (1u << enemies) - 1;
}

// ---- Lava.

int OwFortLava(const OwForts *s, int f, int room, int sx) {
  const OwFortRoom *r = room > 0 ? &kOwForts[f].room[room - 1] : NULL;
  const OwFortPart *guard = room > 0 ? OwFortGuardOf(f, room) : NULL;
  if (guard)
    return sx >= guard->a && sx <= guard->b ? 16 * guard->c : kFortDry;
  return r && r->rate && sx >= r->left && sx <= r->right ? Surface(s, f, room) : kFortDry;
}

int OwFortLavaLeft(const OwForts *s, int f, int room) {
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  const OwFortUse *u = OwFortUseOf(s, f, room);
  int left = u && r->rate ? u->timer[r->water - 1] - kFortLavaRest : 0;
  return left <= 0 ? -1 : (left - 1) % r->rate + 1 <= kFortLavaRise ? 0 : (left - 1) % r->rate + 1 - kFortLavaRise;
}

// Someone is where the lava runs for.
static bool Past(const OwForts *s, const OwFortUse *u) {
  int f = u->fort - 1;
  const OwFortRoom *r = &kOwForts[f].room[u->room - 1];
  bool right = true;  // The column is to the right of where the room begins.
  for (int i = r->first; i < r->first + r->count; i++)
    if (kOwForts[f].parts[i].kind == kFortStart)
      right = kOwForts[f].parts[i].x < r->start;
  for (int p = 0; p < kOwPlayers; p++) {
    const OwFortMan *m = &s->man[p];
    int x = (m->x + 8) >> 4;
    if (m->alive && m->fort == f + 1 && m->room == u->room && (r->start == kFortKeyColumn ? s->key[p] == f + 1 : right ? x >= r->start : x <= r->start))
      return true;
  }
  return false;
}

// A frame of the room's lava. Its timer runs down to the end of its rest (OwFortTick).
static void Tide(const OwForts *s, OwFortUse *u) {
  int f = u->fort - 1, room = u->room;
  const OwFortRoom *r = &kOwForts[f].room[room - 1];
  uint16_t *timer = &u->timer[r->water - 1];
  bool runs = !u->closing && Past(s, u);
  if (*timer && !runs)
    Fresh(u, f, room), u->fresh = 1;
  if (!*timer && runs && u->level == 16 * r->off)
    *timer = r->rate * (r->off - r->on) + kFortLavaRest, u->channels |= 1u << (r->water - 1), u->dirty = 1;
  if (*timer) {
    int left = *timer > kFortLavaRest ? *timer - kFortLavaRest : 0, rows = (left + r->rate - 1) / r->rate, rise = left - (rows - 1) * r->rate;
    u->level = left ? 16 * (r->on + rows - 1) + (rise < kFortLavaRise ? rise : kFortLavaRise) : 16 * r->on;
  } else {
    int goal = Goal(s, f, room);
    u->level = u->level + kFortLavaDrain < goal ? u->level + kFortLavaDrain : goal;
  }
}

bool OwFortBossBeaten(OwForts *s, int f) {
  for (int room = 1; room <= kOwForts[f].rooms; room++)
    if (ShutGate(f, room) && !OwFortDone(s, f, room)) {
      s->save[f].finished |= 1u << (room - 1);
      return true;
    }
  return false;
}

unsigned OwFortTick(OwForts *s, int players) {
  unsigned near = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    OwFortMan *m = &s->man[p];
    if (p >= players)
      *m = (OwFortMan){0};
    // The key goes back to its chest when its holder dies, leaves the stronghold or the game.
    if (s->key[p] && (!m->alive || !m->room || m->fort != s->key[p] || Late(s, m->fort - 1)))
      s->key[p] = 0;
    if (!m->alive || !m->fort)
      continue;
    int f = m->fort - 1;
    near |= 1u << f;
    // Every room before this one is finished. The boss's room is finished by the boss (OwFortBossBeaten).
    for (int room = 1; room < m->room; room++) {
      if (!OwFortDone(s, f, room) && !OwFortBossRoom(f, room))
        Finish(s, f, room);  // Or in the next frame: a closing room will be free.
    }
    if (!m->room)
      continue;
    if (OwFortDone(s, f, m->room)) {  // Only its lifts still need a clock.
      OwFortUse *u = HasLift(f, m->room) && !Use(s, f, m->room) ? Use(s, -1, 0) : NULL;
      if (u)
        *u = (OwFortUse){.fort = f + 1, .room = m->room, .closing = 1, .level = OwFortLevel(s, f, m->room)};
      continue;
    }
    OwFortUse *u = Use(s, f, m->room);
    if (!u && !(u = Use(s, -1, 0)))
      continue;
    if (!u->fort || u->closing) {
      Fresh(u, f, m->room);
      u->fresh = 1;
    }
  }
  for (int i = 0; i < kFortUses; i++) {
    OwFortUse *u = &s->use[i];
    if (!u->fort)
      continue;
    const OwFortRoom *r = &kOwForts[u->fort - 1].room[u->room - 1];
    if (r->rate)
      Tide(s, u);
    if (u->closing) {
      bool rides = OwFortDone(s, u->fort - 1, u->room) && HasLift(u->fort - 1, u->room) && !Empty(s, u);
      if (rides)
        Beat(s, u);
      else if (!u->dirty && (!kOwForts[u->fort - 1].room[u->room - 1].water || u->level == Goal(s, u->fort - 1, u->room)))
        *u = (OwFortUse){0};
      continue;
    }
    Beat(s, u);
    for (int c = 0; c < kFortChannels; c++)
      if (u->timer[c] && !--u->timer[c]) {
        u->channels &= ~(1u << c), u->dirty = 1;
        if (r->rate && c == r->water - 1) {
          Fresh(u, u->fort - 1, u->room), u->fresh = 1;
          break;
        }
      }
    u->empty = Empty(s, u) ? u->empty + 1 : 0;
    if (u->empty >= kFortEmptyFrames) {
      Fresh(u, u->fort - 1, u->room);
      u->closing = 1;
    }
  }
  return near;
}

// ---- The saved bytes.

void OwFortPut(const OwForts *s, uint8_t *p) {
  memset(p, 0, kFortSaveBytes);
  for (int f = 0; f < kFortMax; f++, p += 8) {
    const OwFortSave *v = &s->save[f];
    p[0] = v->finished, p[1] = v->finished >> 8, p[2] = v->checkpoint, p[3] = v->locks;
    memcpy(p + 4, v->chests, 4);
  }
  for (int i = 0; i < kFortUses; i++, p += 32) {
    const OwFortUse *u = &s->use[i];
    p[0] = u->fort, p[1] = u->room, p[2] = u->channels, p[3] = u->closing;
    for (int c = 0; c < kFortChannels; c++)
      p[4 + 2 * c] = u->timer[c], p[5 + 2 * c] = u->timer[c] >> 8;
    memcpy(p + 12, u->push, 2 * kFortPushes);
    p[28] = u->clock, p[29] = u->clock >> 8, p[30] = u->empty;
    p[31] = OwFortLevelRow(u->level);  // Free until version 22, and 0 in rooms without water.
  }
  memcpy(p, s->key, 4);
}

bool OwFortGet(OwForts *s, const uint8_t *p, int forts) {
  *s = (OwForts){0};
  for (int f = 0; f < forts; f++, p += 8) {
    OwFortSave *v = &s->save[f];
    int rooms = f < kFortCount ? kOwForts[f].rooms : 0;
    v->finished = p[0] | p[1] << 8, v->checkpoint = p[2], v->locks = p[3];
    memcpy(v->chests, p + 4, 4);
    if (v->finished >> rooms || v->checkpoint > rooms || (!rooms && (v->locks || p[4] || p[5] || p[6] || p[7])))
      return false;
  }
  for (int i = 0; i < kFortUses; i++, p += 32) {
    if (!p[0])
      continue;
    int f = p[0] - 1, room = p[1];
    if (f >= kFortCount || !room || room > kOwForts[f].rooms || p[2] >> kFortChannels || p[3] > 1 || p[30] > kFortEmptyFrames ||
        Use(s, f, room))
      return false;
    OwFortUse *u = &s->use[i];
    if (OwFortDone(s, f, room))
      *u = (OwFortUse){.fort = f + 1, .room = room, .dirty = 1};
    else
      Fresh(u, f, room);  // The enemies are not saved: they appear again.
    int pushes = 0;
    const OwFortRoom *r = &kOwForts[f].room[room - 1];
    int most = r->rate ? r->end : r->off < r->on ? r->on : r->off;
    if (r->water ? p[31] < (r->off < r->on ? r->off : r->on) || p[31] > most : p[31])
      return false;
    u->level = 16 * p[31];
    for (int k = r->first; k < r->first + r->count; k++)
      pushes += OwFortFalls(&kOwForts[f].parts[k]);
    for (int k = 0; k < pushes && !OwFortDone(s, f, room); k++) {
      int x = p[12 + 2 * k], y = p[13 + 2 * k];
      if (OwFortRoomAt(f, x, y) != room || kOwForts[f].map[y][x] == '#')
        return false;
      u->push[k][0] = x, u->push[k][1] = y;
    }
    u->channels = p[2], u->closing = p[3], u->clock = p[28] | p[29] << 8, u->empty = p[30];
    for (int c = 0; c < kFortChannels; c++) {
      u->timer[c] = p[4 + 2 * c] | p[5 + 2 * c] << 8;
      if (u->timer[c] > 3600)
        return false;
    }
  }
  for (int i = 0; i < 4; i++)
    if ((s->key[i] = p[i]) > kFortCount)
      return false;
  return true;
}
