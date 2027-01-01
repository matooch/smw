#include "ow_plants.h"
#include "ow_rng.h"
#include "ow_spawn.h"
#include "ow_scene.h"
#include "ow_inv.h"
#include "ow_items.h"
#include "ow_world.h"

// One 3-5 column patch per 32 columns. Reserve a margin on either side.
static int Patch(uint64_t seed, int x) {
  uint32_t h = OwHash3(seed + 150, x >> 5, 0);
  int offset = (x & 31) - 2 - (int)(h % 24);
  return (unsigned)offset < 3 + (h >> 8) % 3 ? 1 + ((h >> 16) & 1) : 0;
}

int OwFieldPlant(uint64_t seed, int x, int tile) {
  uint32_t h = OwHash3(seed + 150, x, 1);
  if (Patch(seed, x) && OwStyleOf(seed, x) == kStyleMeadow) return kMatPlant;
  if (OwFoliage(tile) || h % 13) return tile;
  return kMatTuft + (h >> 8) % 3;
}

// Ticket 278: a few of the plants that stand on the ground are power-ups. kWildCount: this one is not.
static OwPlant PowerUp(uint64_t seed, int x, int y, int tile, int biome, int ground) {
  bool deep = y >= ground, moss = biome == kBiomeIdUpperCaverns && tile != kMatBush, cap = biome == kBiomeIdDeepCaverns && tile == kMatPlant;
  if (!(OwWorldRules() & kOwTroves) || (deep ? !moss && !cap : y != ground - 1)) return kWildCount;
  uint32_t h = OwHash3(seed + 278, x, y);
  if (deep) return h % 40 ? kWildCount : kWildMushroom;
  switch (biome) {
  case kBiomeIdForest: return h % 24 ? kWildCount : kWildMushroom;
  case kOwBiomeDesert: return h % 80 ? kWildCount : kWildFlower;
  case kOwBiomeSnow: return h % 80 ? kWildCount : kWildIceFlower;
  default: return kWildCount;
  }
}

OwPlant OwPlantAt(uint64_t seed, int x, int y, int tile) {
  uint32_t h = OwHash3(seed + 150, x, y);
  int v = (h >> 16) & 1, ground = OwSurface2(seed, x);
  int b = OwSpawnBiome(seed, x, y);
  OwPlant power = PowerUp(seed, x, y, tile, b, ground);
  if (power != kWildCount) return power;
  if (b < kBiomeIdUpperCaverns || b >= kBiomeIdCount) {
    if (y >= ground) return kWildRoots;
    switch (b) {
    case kOwBiomeDesert: return tile == kMatTuft ? kWildDry : kWildThorn;
    case kOwBiomeSnow: return tile == kMatBush ? kWildSnow : kWildBare;
    case kBiomeIdForest:
      if (tile == kMatPlant && y < ground - 1) return kWildVine;
      return tile == kMatBush ? kWildBerry0 + v : kWildFern0 + v;
    case kBiomeIdSky: return tile == kMatPlant && y < ground - 1 ? kWildTrail : kWildAir;
    case kBiomeIdNight: return tile == kMatBush ? kWildMoon : tile == kMatPlant ? kWildPuff : kWildGlow0 + v;
    case kBiomeIdKingdom: return tile == kMatTuft ? kWildGrain0 + v : tile == kMatBush ? kWildBush : kWildBed;
    default:
      if (tile == kMatPlant && y == ground - 1 && Patch(seed, x))
        return Patch(seed, x) == 1 ? kWildRoot : kWildGrain0 + v;
      return tile == kMatBush ? kWildBerry0 + v : tile == kMatPlant ? kWildBloom : kWildTuft0 + v;
    }
  }
  switch (b) {
  case kBiomeIdRootHollow: return tile == kMatBush ? kWildRoots : tile == kMatPlant ? kWildBerry0 + v : kWildPaleFern;
  case kBiomeIdMushroomGrotto: return h % 6 == 0 ? kWildBounce : h % 6 == 1 ? kWildPuff : kWildGlow0 + v;
  case kBiomeIdFloodedMaze: return tile == kMatBush ? kWildShell : kWildKelp;
  case kBiomeIdGhostCellar: return kWildWeb;
  case kBiomeIdCastleRuins: return kWildIvy;
  case kBiomeIdLavaCave: return kWildFire;
  case kBiomeIdLavaLayer: return kWildStump;
  case kBiomeIdDeepCaverns: return tile == kMatBush ? kWildPaleVine : kWildGlow0 + v;
  default: return tile == kMatTuft ? kWildMoss0 + v : kWildGlow0 + v;
  }
}

int OwPlantDrop(OwPlant plant) {
  switch (plant) {
  case kWildBerry0: case kWildBerry1: return 110;
  case kWildRoot: return 111;
  case kWildGrain0: case kWildGrain1: return 112;
  case kWildGlow0: case kWildGlow1: return 113;
  case kWildFire: return 124;
  case kWildBounce: case kWildPuff: return 123;
  case kWildShell: return 0;
  case kWildMushroom: return kOwItemMushroom;
  case kWildFlower: return kOwItemFlower;
  case kWildIceFlower: return kOwItemIceFlower;
  default: return 90;
  }
}

static int Rock(int id) {
  return (id >= kMatGrass && id <= kMatGem) || id == kMatCoal || id == kMatNova || id == kMatLedge;
}

// Before outposts and forts, after coin blocks. Leave liquids intact, including
// the air bells in the flooded maze. Hang only on a known ceiling.
void OwCavePlants(uint64_t seed, int x0, int y0, uint8_t out[kOwChunk][kOwChunk]) {
  for (int r = 0; r < kOwChunk; r++) {
    for (int c = 0; c < kOwChunk; c++) {
      int old = out[r][c];
      if (old != kMatAir && !OwFoliage(old)) continue;
      int x = x0 + c, y = y0 + r;
      int below = r < 31 ? out[r + 1][c] : kMatAir;
      int floor = Rock(below), roof = r && Rock(out[r - 1][c]);
      if (!floor && !roof && below != kMatWater && !old) continue;
      uint32_t h = OwHash3(seed + 0x150, x, y);
      int depth, u, v, t = 0;
      int b = OwDeepBiomeAt(seed, x, y, &depth);
      switch (b) {
      case kBiomeIdFloodedMaze:
        if (below != kMatWater) continue;
        OwPocketOrigin(seed, x, y, &u, &v);
        if (y - v != 13) continue;
        if (x - u == 23 || x - u == 55) t = kMatBush;
        else if (!(h % 4)) t = kMatTuft;
        break;
      case kBiomeIdLavaCave:
        if (!floor) continue;
        OwPocketOrigin(seed, x, y, &u, &v);
        if ((x - u == 28 || x - u == 52) && (y - v == 39 || y - v == 40)) t = kMatPlant;
        break;
      case kBiomeIdRootHollow:
        if (old || (floor && !(h % 4)))
          t = r >= 3 && !out[r-3][c] && !out[r-2][c] && !out[r-1][c] && (h & 4) ? kMatPlant : kMatTuft;
        else if (roof && !(h % 4)) t = kMatBush;
        break;
      case kBiomeIdMushroomGrotto:
        if (floor && !(h % 3)) t = kMatTuft;
        break;
      case kBiomeIdGhostCellar: case kBiomeIdCastleRuins:
        if (roof && !(h % 8)) t = kMatBush;
        break;
      case kBiomeIdLavaLayer:
        if (floor && !(h % 5)) t = kMatTuft;
        break;
      default:
        if (h % 6) continue;
        OwBiomeLayer layer = OwLayerAt(x, y, y < 184 ? OwSurface2(seed, x) : 120);
        if (layer == kOwLayerAboveSurface) continue;
        if (layer == kOwLayerSurface) {
          if (roof) t = kMatBush;
        } else if (layer == kOwLayerUpperCaverns) {
          if (floor) t = (h >> 8) % 11 ? kMatTuft : kMatPlant;
        } else if (layer == kOwLayerDeepCaverns && (floor || roof)) {
          t = floor ? kMatPlant : kMatBush;
        }
      }
      if (t && !OwShaftNear(seed, x, 2)) out[r][c] = t;
    }
  }
}
