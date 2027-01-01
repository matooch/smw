#include "ow_trove.h"
#include "ow_chasm.h"
#include "ow_fort.h"
#include "ow_items.h"
#include "ow_landmark.h"
#include "ow_rng.h"
#include "ow_well.h"
#include <stdlib.h>

// kSide, kAbove, kBelow: what must be plain terrain around a chest. kEdge keeps all of it inside the chunk.
enum { kSide = 4, kAbove = 3, kBelow = 2, kEdge = kOwChunk - 1, kBand = 5, kFirstDeep = 8, kLastDeep = 13 };
enum { kPlain, kHilltop, kBranch, kTree, kPit, kLooks };

// Air to stand in, with what may be drawn behind or grow there.
static bool Room(int t) { return t == kMatAir || t == kMatCoin || OwFoliage(t) || OwHillBody(t); }

static bool Rock(int t) { return t != kMatBedrock && t != kMatWood && t != kMatAir && OwNaturalMaterial(t); }

// Nothing built, no liquid and no other chest.
static bool Wild(int t) {
  return Room(t) || Rock(t) || OwOneWay(t) || t == kMatWood || t == kMatStalk || t == kMatLeaf;
}

static bool NearFort(uint64_t seed, int x, int y) {
  for (int f = 0; f < OwFortCount(); f++) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    const OwFortDef *d = OwFortDefAt(f);
    if (abs(s->stump - x) <= 16 && y < s->y + d->h) return true;
    if (x >= s->x - 16 && x < s->x + d->w + 16 && y >= s->y - 12 && y < s->y + d->h + 12) return true;
  }
  return OwFortHouseNear(seed, x, kLotRamp + 4) != 0 && y < 170;
}

static bool NearLandmark(uint64_t seed, int x, int y) {
  for (int k = 1; k < kLandmarkKinds; k++) {
    int w = OwLandmarkPitch(k);
    OwLandmark a = OwLandmarkIn(seed, k, x / w - (x % w < 0));  // They stand a quarter of a band from its edge.
    if (a.kind && abs(a.x - x) <= 12 && y >= a.y - 24 && y <= a.y + 12) return true;
  }
  return false;
}

// Columns and rows where a chest would be in or beside something that is there already.
static bool Taken(uint64_t seed, int x, int y, bool deep) {
  int u, v;
  for (int i = -6; i <= 6; i += 6) {
    OwChasm c;
    if (y < 224 && (OwVillageAt(seed, x + i).count || OwChasmAt(seed, x + i, &c))) return true;
    if (!deep) continue;
    if (OwOutpostAt(seed, x + i).count) return true;
    for (int j = -6; j <= 6; j += 6)
      if (OwPocketOrigin(seed, x + i, y + j, &u, &v) != kBiomeIdCount || OwDeepBiomeAt(seed, x + i, y + j, &u) != kBiomeIdCount) return true;
  }
  if (deep)
    for (int i = -1; i <= 1; i++) {
      OwChamber c;
      if (OwChamberIn(seed, x / kOwChamberRegion + i, &c) && x >= c.left - 30 && x < c.left + c.width + 30 &&
          y >= c.top - 6 && y < c.top + c.height + 6) return true;
    }
  return NearFort(seed, x, y) || NearLandmark(seed, x, y);
}

static bool Terrain(uint8_t out[kOwChunk][kOwChunk], int c, int r) {
  for (int j = r - kAbove; j <= r + kBelow; j++)
    for (int i = c - kSide; i <= c + kSide; i++)
      if (!Wild(out[j][i])) return false;
  return true;
}

// ---- Underground: two chunks in every block of 64 x 64, three in the deep, if their caves have a place for one.

static bool Floor(int t) { return !OwPassable(t); }

// Two rows of floor: a lone vein of ore hangs in the air of some caves.
static bool CaveSpot(uint8_t out[kOwChunk][kOwChunk], int c, int r) {
  if (!Floor(out[r + 1][c]) || !Floor(out[r + 2][c]) || !Room(out[r][c]) || !Room(out[r - 1][c]) || !Room(out[r - 2][c])) return false;
  for (int s = -1; s <= 1; s += 2)
    if (Room(out[r][c + s]) && Room(out[r - 1][c + s]) && Floor(out[r + 1][c + s])) return true;
  return false;
}

// A closed niche, two cells wide, behind one block of a cave's wall on side -s.
static bool NicheSpot(uint8_t out[kOwChunk][kOwChunk], int c, int r, int s) {
  for (int j = r - 2; j <= r + 1; j++)
    for (int i = -2; i <= 1; i++)
      if (!Rock(out[j][c + i * s])) return false;
  if (out[r + 1][c] == kMatDirt || out[r + 1][c - s] == kMatDirt) return false;  // Uncovered, it would read back as grass.
  return Room(out[r][c - 3 * s]) && Room(out[r - 1][c - 3 * s]) && Floor(out[r + 1][c - 3 * s]);
}

static void Cave(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]) {
  uint32_t block = OwHash3(seed + 278, cx >> 1, cy >> 1);
  int order = ((cx & 1) + 2 * (cy & 1)) ^ (block & 3);  // 3 is the chunk across from 0.
  if (order == 1 || (order == 2 && cy < kFirstDeep)) return;
  int x0 = cx * kOwChunk, y0 = cy * kOwChunk;
  // A fifth of them are behind a wall, if the caves here have one for it.
  for (int niche = OwHash3(seed + 279, cx, cy) % 5 == 0; niche >= 0; niche--) {
    int bc = 0, br = 0, bs = 0;
    uint32_t best = 0;
    for (int r = kAbove; r < kOwChunk - kBelow; r++)
      for (int c = kSide; c <= kEdge - kSide; c++) {
        int s = !niche ? 0 : OwHash3(seed + 280, x0 + c, y0 + r) & 1 ? 1 : -1;
        if (niche ? !NicheSpot(out, c, r, s) : !CaveSpot(out, c, r)) continue;
        uint32_t h = OwHash3(seed + 281, x0 + c, y0 + r);
        if (h <= best || y0 + r < OwSurface2(seed, x0 + c) + 8 || !Terrain(out, c, r) || Taken(seed, x0 + c, y0 + r, true)) continue;
        best = h, bc = c, br = r, bs = s;
      }
    if (!best) continue;
    if (bs) out[br][bc - bs] = out[br - 1][bc - bs] = out[br - 1][bc] = kMatAir;
    out[br][bc] = kMatChest;
    return;
  }
}

// ---- On the surface: one chunk in every kBand that has room for one.

static int Mod(int a, int n) { return (a % n + n) % n; }

// The chunk row that holds the ground of the chunk column and what stands on it, or -1.
static int GroundRow(uint64_t seed, int cx, int start) {
  int mid = cx * kOwChunk + kOwChunk / 2, y = OwSurface2(seed, mid);
  if ((y & 31) < 8 || (y & 31) > 29 || abs(mid - start) < 64 || abs(mid - 16) < 64) return -1;
  for (int i = -8; i <= 8; i += 8)
    if (Taken(seed, mid + i, y - 1, false)) return -1;
  return y >> 5;
}

static OW_THREAD_LOCAL struct {
  uint64_t seed;
  int start;
  bool valid;
  struct { int band, cx, cy; bool known; } cell[64];
} memo;
void OwTroveForget(void) { memo.valid = false; }

static int Start(uint64_t seed) { return OwVillageAt(seed, OwNearestVillageStart(seed, 16)).left; }

static bool SurfaceChunk(uint64_t seed, int cx, int cy) {
  if (!memo.valid || memo.seed != seed) {
    memo.seed = seed, memo.start = Start(seed), memo.valid = true;
    for (int i = 0; i < 64; i++) memo.cell[i].known = false;
  }
  int band = (cx - Mod(cx, kBand)) / kBand, i = band & 63;
  if (!memo.cell[i].known || memo.cell[i].band != band) {
    int first = OwHash3(seed + 282, band, 0) % kBand;
    memo.cell[i].band = band, memo.cell[i].cy = -1, memo.cell[i].known = true;
    for (int k = 0; k < kBand && memo.cell[i].cy < 0; k++) {
      memo.cell[i].cx = band * kBand + (first + 2 * k) % kBand;
      memo.cell[i].cy = GroundRow(seed, memo.cell[i].cx, memo.start);
    }
  }
  return memo.cell[i].cx == cx && memo.cell[i].cy == cy;
}

static int Look(uint8_t out[kOwChunk][kOwChunk], const int surf[kOwChunk], int c, int y, int r) {
  int floor = out[r + 1][c];
  if (y + 1 != surf[c]) return OwHillTop(floor) ? kHilltop : kBranch;
  for (int i = -2; i <= 2; i++)
    if (out[r][c + i] == kMatWood) return kTree;
  int left = surf[c], right = surf[c];
  for (int i = 1; i <= kSide; i++) {
    if (surf[c - i] < left) left = surf[c - i];
    if (surf[c + i] < right) right = surf[c + i];
  }
  return left < surf[c] && right < surf[c] ? kPit : kPlain;
}

static void Surface(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]) {
  int x0 = cx * kOwChunk, y0 = cy * kOwChunk, surf[kOwChunk], bc = 0, br = 0;
  int want = 1 + OwHash3(seed + 283, cx, cy) % (kLooks - 1);
  uint32_t best = 0;
  for (int c = 0; c < kOwChunk; c++) surf[c] = OwSurface2(seed, x0 + c);
  for (int r = kAbove; r < kOwChunk - kBelow; r++)
    for (int c = kSide; c <= kEdge - kSide; c++) {
      int floor = out[r + 1][c], y = y0 + r;
      if (y >= surf[c] || !Room(out[r][c]) || !Room(out[r - 1][c]) || !Room(out[r - 2][c])) continue;
      if (y + 1 == surf[c] ? !Floor(floor) : !OwHillTop(floor) && floor != kMatLedge && floor != kMatCap) continue;
      int look = Look(out, surf, c, y, r);
      uint32_t h = (OwHash3(seed + 281, x0 + c, y) >> 2) + ((look == want ? 2u : look != kPlain) << 30);
      if (h <= best || !Terrain(out, c, r) || OwShaftNear(seed, x0 + c, 4) || Taken(seed, x0 + c, y, false)) continue;
      int well = OwWellInRegion(seed, OwSurfaceRegion(seed, x0 + c));
      if (well >= x0 + c - 4 && well <= x0 + c + 4) continue;
      best = h, bc = c, br = r;
    }
  if (best) out[br][bc] = kMatChest;
}

void OwTroveChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]) {
  if (cy >= 4 && cy <= kLastDeep) Cave(seed, cx, cy, out);
  if (cy >= 2 && cy <= 4 && SurfaceChunk(seed, cx, cy)) Surface(seed, cx, cy, out);
}

// ---- What is in them.

int OwTroveTier(uint64_t seed, int x, int y) {
  int tier = y < OwSurface2(seed, x) ? 0 : y < 230 ? 1 : y < 340 ? 2 : 3;
  tier += abs(x - Start(seed)) > 1400;
  return tier > 3 ? 3 : tier;
}

OwChest OwTroveLoot(uint64_t seed, int x, int y) {
  enum { kPool = 8 };
  // Item and the most of it; the least is half.
  static const struct { uint8_t item, most; } pool[4][kPool] = {
    {{110, 6}, {kOwItemTorch, 8}, {kMatWood, 12}, {114, 3}, {122, 3}, {kMatCopper, 8}, {kChestCoins, 15}, {90, 6}},
    {{114, 4}, {kOwItemTorch, 12}, {32, 5}, {kMatIron, 8}, {kMatCoal, 10}, {123, 2}, {kChestCoins, 25}, {kOwItemBomb, 3}},
    {{115, 3}, {kOwItemTorch, 16}, {33, 5}, {kMatSilver, 8}, {kMatRope, 10}, {124, 2}, {kChestCoins, 40}, {kOwItemBomb, 5}},
    {{117, 2}, {kOwItemFrostBomb, 4}, {34, 5}, {kMatGold, 8}, {kMatGem, 3}, {35, 3}, {kChestCoins, 60}, {kOwItemBomb, 8}},
  };
  static const uint8_t rare[] = {kOwItemCape, kOwItemFlower, kOwItemIceFlower}, odds[] = {30, 30, 20, 12};
  OwChest c = {.x = x, .y = y};
  OwRng rng;
  OwRngSeed(&rng, OwHash3(seed + 284, x, y));
  int tier = OwTroveTier(seed, x, y), n = 3 + OwRngRange(&rng, 2);
  // An odd step through eight entries never meets one twice.
  int at = OwRngRange(&rng, kPool), step = 1 + 2 * OwRngRange(&rng, kPool / 2);
  for (int i = 0; i < n; i++, at += step) {
    int most = pool[tier][at % kPool].most, least = (most + 1) / 2;
    c.item[i] = pool[tier][at % kPool].item;
    c.count[i] = least + OwRngRange(&rng, most - least + 1);
  }
  if (!OwRngRange(&rng, 6)) c.item[n] = kOwItemMushroom, c.count[n++] = 1;
  if (!OwRngRange(&rng, odds[tier])) c.item[n] = rare[OwRngRange(&rng, 3)], c.count[n] = 1;
  return c;
}
