#include "ow_landmark.h"
#include "ow_chasm.h"
#include "ow_egg.h"
#include "ow_fort.h"
#include "ow_rng.h"
#include "ow_scene.h"
#include "ow_village.h"
#include "ow_well.h"
#include <stdlib.h>

// One candidate per band, retrying within it for the right biome.
// Different surface kinds require disjoint biomes. The other three live
// in separate depth bands. Leave half a pitch between like neighbours.
static const int pitch[] = {0, 1500, 600, 800, 1000, 1500, 1400, 700, 1200, 1500};
int OwLandmarkPitch(int kind) { return pitch[kind]; }

static int Band(int x, int kind) {
  return x / pitch[kind] - (x % pitch[kind] < 0);
}

static bool Clear(uint64_t seed, OwLandmark a, int start) {
  int x = a.x, l = x - 7, r = x + 7, ex, ey;
  if (!OwInWorld(l) || !OwInWorld(r) || abs(x - 16) <= 207 || abs(x - start) <= 207) return false;
  bool cave = a.kind == kCamp || a.kind == kGeode || a.kind == kForge;
  if (!cave) {
    static const uint8_t styles[kLandmarkKinds] = {
      [kTower] = kStyleMeadow, [kCaravan] = kStyleDesert, [kElder] = kStyleForest,
      [kCrater] = kStyleNight, [kGiant] = kStyleSnow, [kKite] = kStyleSky};
    OwStyle style = styles[a.kind];
    if (OwStyleOf(seed, l) != style || OwStyleOf(seed, r) != style || OwShaftNear(seed, x, 8)) return false;
    for (int i = l; i <= r; i++)
      if (abs(OwSurface2(seed, i) - a.y) > 2) return false;
  }
  for (int f = 0; f < OwFortCount(); f++) {
    const OwFortSite *s = OwFortSiteAt(seed, f);
    int pad = kLotYard + kLotRamp;
    if (abs(s->stump - x) <= 16 || (l < s->x + OwFortDefAt(f)->w + pad && r >= s->x - pad)) return false;
  }
  if (OwEggChest(seed, &ex, &ey) && abs(x - ex) <= 16) return false;
  for (int i = l; i <= r; i++) {
    int left;
    OwChasm c;
    if (OwVillageSite(seed, i, &left) || OwChasmAt(seed, i, &c)) return false;
    if (cave && OwOutpostAt(seed, i).count) return false;
  }
  for (int i = OwSurfaceRegion(seed, l); i <= OwSurfaceRegion(seed, r); i++) {
    int well = OwWellInRegion(seed, i);
    if (well >= l && well <= r) return false;
  }
  if (cave) {
    // Reject whole pocket rectangles, including their pools and rims.
    for (int i = l; i <= r; i += 14)
      for (int j = a.y - 10; j <= a.y + 6; j += 16) {
        int u, v;
        if (OwPocketOrigin(seed, i, j, &u, &v) != kBiomeIdCount) return false;
      }
    for (int i = x / kOwChamberRegion - 2; i <= x / kOwChamberRegion + 1; i++) {
      OwChamber c;
      if (OwChamberIn(seed, i, &c) && l < c.left + c.width + 26 && r >= c.left - 26 &&
          a.y + 6 >= c.top - 3 && a.y - 10 <= c.top + c.height + 3) return false;
    }
  }
  return true;
}

// The largest world spans fewer than 16 bands. Invalidate with the other
// structure caches when rules or fort places change (including on workers).
static OW_THREAD_LOCAL struct {
  uint64_t seed;
  int start;
  bool valid;
  struct { int band; bool known; OwLandmark site; } cell[kLandmarkKinds][16];
} memo;

void OwLandmarkForget(void) { memo.valid = false; }

OwLandmark OwLandmarkIn(uint64_t seed, int kind, int band) {
  if (!(OwWorldRules() & kOwLandmarks) || kind < 1 || kind >= kLandmarkKinds) return (OwLandmark){0};
  if (kind >= kCrater && !(OwWorldRules() & kOwLastLandmarks)) return (OwLandmark){0};
  if (!memo.valid || memo.seed != seed) {
    memo.seed = seed;
    memo.start = OwVillageAt(seed, OwNearestVillageStart(seed, 16)).left - 2;
    memo.valid = true;
    for (int i = 1; i < kLandmarkKinds; i++)
      for (int j = 0; j < 16; j++) memo.cell[i][j].known = false;
  }
  int slot = band & 15;
  if (memo.cell[kind][slot].known && memo.cell[kind][slot].band == band) return memo.cell[kind][slot].site;
  int w = pitch[kind];
  OwLandmark site = {0};
  for (int i = 0; i < (kind < kCrater ? 32 : 96); i++) {  // Snow and night are narrow: look harder.
    uint32_t h = OwHash3(seed + 271, band, kind * 32 + i);
    int x = band * w + w / 4 + (int)(h % (w / 2));
    int y = kind == kCamp ? 202 + (h >> 16) % 70 : kind == kGeode ? 320 + (h >> 16) % 90 : kind == kForge ? 460 + (h >> 16) % 30 : OwSurface2(seed, x);
    site = (OwLandmark){kind, x, y};
    if (Clear(seed, site, memo.start)) break;
    site = (OwLandmark){0};
  }
  memo.cell[kind][slot].known = true;
  memo.cell[kind][slot].band = band;
  memo.cell[kind][slot].site = site;
  return site;
}

// Templates read top to bottom. Spaces preserve the original terrain.
// Both climbs have an uninterrupted rope through a gap in the landing.
static const struct { int top; const char *row[20]; } shape[] = {
  [kTower] = {-16, {
    ".....L.....", "...LLLLL...", "..LL...LL..", "..C..R..S..", ".====R====.",
    "..B..R..BL.", "..BL.R..B..", "..B..R.LB..", "..B..R..B..", "..===R===..",
    "..B..R..B..", "..B..R..BL.", "..BL.R..B..", "..W..R..W..", "..W..R..W..",
    "..W..R..W..", "ggBBBBBBBgg", "ddddddddddd", "ddddddddddd"}},
  [kCamp] = {-8, {
    "  #######  ", " #...R...# ", "#....R....#", "#....R....#", ".....R.....",
    ".....R.....", ".....R.....", ".C..TR.S.T.", "PPPPPPPPPPP"}},
  [kCaravan] = {-12, {
    "...........", "...........", "...........", "...........", "...........",
    "...........", "...........", "...........", "...........",
    "...........", "...HHHHH...", "..HHHHHHH..", "sssPPPPPsss", "ssP.....Pss",
    "ssP.....Pss", "ssPC.C.CPss", "ssPPPPPPPss", "ssBBsssBBss"}},
  // Gold ore is the existing hardness-60, silver-tier shell.
  [kGeode] = {-3, {
    "    ooo    ", ".. oG.Go   ", "..o.....o  ", ".ToG...Go  ", "##o.....o  ",
    "   ooGoo   ", "    ooo    "}},
  [kElder] = {-16, {
    "...LLLLL...", ".LLLLLLLLL.", "LLLLLLLLLLL", "LLC..R...LL", "L====R====L",
    "..WW.R.WW..", "..WW.R.WWL.", ".LWW.R.WW..", "..WW.R.WW..", "..W==R==W..",
    "..WW.R.WW..", "..WW.R.WW..", ".WWW.R.WWW.", ".WW..R..WW.", ".W...R...W.",
    "W....R....W", "ggggggggggg", "ddddddddddd", "ddddddddddd"}},
  [kCrater] = {-8, {
    "...........", "...........", "...........", "...........", "...........",
    "...........", "...........", "##.......##", "d##.....##d", "dd#.....#dd",
    "dd##NN.##dd", "ddd#NNN#ddd", "ddd##N##ddd", "dddd###dddd", "ddddddddddd"}},
  [kGiant] = {-14, {
    "...iiiii...", "..iiiiiii..", "..i#iii#i..", "..iiiiiii..", "...iiiii...",
    "iiiiiiiiiii", "iiiiiiiiiii", "ii.iiiii.ii", "iiiiiiii.ii", "iCiiiiii.ii",
    "iii.iii....", "..iii.iii..", "..iii.iii..", "..iii.iii..", "nnnnnnnnnnn",
    "ddddddddddd", "ddddddddddd"}},
  [kKite] = {-14, {
    "..HH.......", ".HHHH......", ".H.HW......", "..HHW......", "...HWR.C...",
    "..==WR===..", "....WR.....", "....WR.....", "....WR.....", "....WR.....",
    "....WR.....", "....WR.....", "....WR.....", "....WR.....", "ggggggggggg",
    "ddddddddddd", "ddddddddddd"}},
  [kForge] = {-7, {
    "  #######  ", " #.......# ", "#.........#", "#.........#", "#.........#",
    "#..T...T..#", "#..FA..C..#", "#~BBBBBBB~#", "###########"}}
};

static int Tile(OwLandmark a, int x, int y) {
  static const uint8_t mat[128] = {
    ['L']=kMatLeaf, ['R']=kMatRope, ['S']=kMatSign, ['C']=kMatChest, ['=']=kMatLedge,
    ['B']=kMatStoneBrick, ['g']=kMatGrass, ['d']=kMatDirt, ['#']=kMatStone, ['T']=kOwTorch,
    ['P']=kMatPlank, ['H']=kMatRoof, ['s']=kMatSand, ['o']=kMatGold, ['G']=kMatGem, ['W']=kMatWood,
    ['N']=kMatNova, ['i']=kMatIce, ['n']=kMatSnow, ['F']=kMatFurnace, ['A']=kMatAnvil, ['~']=kMatLava
  };
  int u = x - a.x + 5, v = y - a.y - shape[a.kind].top;
  if ((unsigned)u >= 11 || (unsigned)v >= 20 || !shape[a.kind].row[v]) return -1;
  int ch = shape[a.kind].row[v][u];
  return ch == ' ' ? -1 : mat[ch];
}

OwLandmark OwLandmarkAt(uint64_t seed, int x, int y, int tile) {
  for (int k = 1; k < kLandmarkKinds; k++) {
    OwLandmark a = OwLandmarkIn(seed, k, Band(x, k));
    if (a.kind && Tile(a, x, y) == tile) return a;
  }
  return (OwLandmark){0};
}

void OwLandmarkChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]) {
  int l = cx * 32, t = cy * 32;
  for (int k = 1; k < kLandmarkKinds; k++) {
    // A band edge is farther from either possible site than a chunk.
    OwLandmark a = OwLandmarkIn(seed, k, Band(l, k));
    if (!a.kind || a.x + 5 < l || a.x - 5 >= l + 32 || a.y + 5 < t || a.y - 16 >= t + 32) continue;
    for (int j = 0; j < 20 && shape[k].row[j]; j++) {
      int y = a.y + shape[k].top + j;
      if ((unsigned)(y - t) >= 32) continue;
      for (int x = a.x - 5; x <= a.x + 5; x++) {
        int tile = Tile(a, x, y);
        if ((unsigned)(x - l) < 32 && tile >= 0) out[y - t][x - l] = tile;
      }
    }
  }
}

// Fort markers are on the surface, at the apron or stump.
int OwLandmarkFort(uint64_t seed, int x, unsigned found) {
  int best = 0, distance = INT32_MAX;
  for (int f = 0; f < kFortCastle; f++) {
    int d = abs(OwFortSiteAt(seed, f)->stump - x);
    int n = OwFortDefAt(f)->number;
    if (!(found & (1u << (n - 1))) && d < distance) best = n, distance = d;
  }
  return best;
}

// Compare pocket centres, including the off-grid ones around strongholds.
int OwDiaryPocket(uint64_t seed, int x, int y, int *way) {
  int best = kBiomeIdCount, distance = INT32_MAX;
  *way = 0;
  for (int i = OwWorldLeft() - kOwBiomePocketW; i <= OwWorldRight(); i += kOwBiomePocketW)
    for (int j = 180; j < 448; j += kOwBiomePocketH) {
      int l, t;
      int kind = OwPocketOrigin(seed, i, j, &l, &t);
      if (kind == kBiomeIdCount) continue;
      int cx = l + kOwBiomePocketW / 2, dy = t + kOwBiomePocketH / 2 - y;
      int d = (cx - x) * (cx - x) + dy * dy;
      if (OwInWorld(cx) && d < distance) best = kind, distance = d, *way = cx - x;
    }
  return best;
}
