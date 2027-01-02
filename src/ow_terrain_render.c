#include "ow_terrain_render.h"
#include "ow_terrain_pack.h"
#include "ow_blob.h"
#include "ow_slope.h"
#include "ow_world.h"
#include "ow_items.h"
#include "../assets/art/blocks.inc"
#include "ow_matdraw.h"
#include "ow_pocket_draw.h"
#include <stdlib.h>
#include <string.h>

static int s_cache_enabled;
static int s_state;  // 0 untried, 1 ready, -1 failed
static uint8_t s_px[kLookRockEnd][OW_TERRAIN_FRAMES][256];  // pixel indices 0..7 of each 16x16 frame
static uint16_t s_col[kLookRockEnd][8];                    // 0x8000 | BGR555; [0] unused

static uint32_t Noise(int x, int y) {
  uint32_t h = (uint32_t)x * 0x1f123bb5u ^ (uint32_t)y * 0x5f356495u;
  h = (h ^ (h >> 16)) * 0x7feb352du;
  return h ^ (h >> 15);
}

static int BiomeRock(int id) { return id >= kMatEnd && id < kLookRockEnd; }

// Every natural ground meets every other in a ragged seam (ticket 253). Built things keep their straight edges.
static int Blends(int body) { return BiomeRock(body) || OwMatDrawOf(body)->blend == OW_BLEND_NATURAL; }
static int Family(int id) { return BiomeRock(id) ? id : OwMatDrawOf(id)->body; }

static void DecodeTile(const uint8_t *t, int flip_h, int flip_v, uint8_t *dst /* 16-wide, 8x8 block */) {
  for (int r = 0; r < 8; ++r) {
    int sr = flip_v ? 7 - r : r;
    for (int c = 0; c < 8; ++c) {
      int bit = 7 - (flip_h ? 7 - c : c);
      dst[r * 16 + c] = (uint8_t)(((t[2 * sr] >> bit) & 1) | (((t[2 * sr + 1] >> bit) & 1) << 1) | (((t[16 + sr] >> bit) & 1) << 2));
    }
  }
}

int OwTerrainRenderReady(void) {
  if (s_state)
    return s_state > 0;
  s_state = -1;
  if (!OwTerrainPackCount())
    return 0;
  static const char *const rocks[] = {"volcanic", "flooded-crystal-maze", "lava-cave", "ghost-cellar", "castle-ruins",
                                      "mushroom-grotto", "forest-root-hollow"};  // In OwBiomeId order.
  // Render-only stand-ins until these materials have dedicated packs.
  static const int aliases[kMatCap + 1] = {
    [kMatStalk] = kMatSand, [kMatCap] = OW_TERRAIN_THEME,
  };
  for (int k = kMatGrass; k < kLookRockEnd; ++k) {
    int alias = k <= kMatCap ? aliases[k] : 0;
    if (!alias && !OwNaturalMaterial(k) && !BiomeRock(k)) continue;
    int pack = BiomeRock(k) ? OW_TERRAIN_THEME : alias ? alias : k;
    const OwTerrainPackData *p = OwTerrainPack(BiomeRock(k) ? rocks[k - kMatEnd] : k == kMatCap ? "mushroom-forest" : OwMatPackName(OwMatDrawOf(pack)->pack));
    if (!p || p->registry_id != pack)
      return 0;
    for (int i = 0; i < 7; ++i)
      s_col[k][i + 1] = 0x8000 | p->palette[i];
    for (int f = 0; f < OW_TERRAIN_FRAMES; ++f)
      for (int q = 0; q < 4; ++q) {  // TL, BL, TR, BR
        uint16_t w = p->frames[f * 4 + q];
        if ((w & 0x3fff) >= p->used_tiles)
          return 0;
        DecodeTile(p->tiles + 24 * (w & 0x3fff), w >> 14 & 1, w >> 15 & 1,
                   &s_px[k][f][(q & 1) * 8 * 16 + (q >> 1) * 8]);
      }
  }
  const char *setting = getenv("SMW_OW_TERRAIN_CACHE");
  s_cache_enabled = !setting || strcmp(setting, "0");
  s_state = 1;
  return 1;
}

// Foliage, liquids and ledges never join terrain edges or participate in blending.
static int Ground(int id) { return id == kOwTorch || OwFoliage(id) || (id >= kMatWater && id != kOwTerrainOutOfRange) ? kMatAir : id; }

static int Fam(OwTerrainCellFn cell, int tx, int ty, int self) {
  int v = cell(tx, ty);
  return v == kOwTerrainOutOfRange ? self : Family(v);  // Out of range: no look of its own.
}

// blend.js field(): the material family that owns native pixel (x, y).
static int Field(OwTerrainCellFn cell, int x, int y) {
  int tx = x >> 4, ty = y >> 4, id = cell(tx, ty);
  if (id == kOwTerrainOutOfRange)
    id = kMatStone;
  int a = Family(id);
  if (!Blends(a))
    return a;
  int dx = (x & 15) < 8 ? -1 : 1, dy = (y & 15) < 8 ? -1 : 1;
  int u = (x & 15) < 15 - (x & 15) ? (x & 15) : 15 - (x & 15), v = (y & 15) < 15 - (y & 15) ? (y & 15) : 15 - (y & 15);
  int b = Fam(cell, tx + dx, ty, a), c = Fam(cell, tx, ty + dy, a), d = Fam(cell, tx + dx, ty + dy, a);
  if (a == b && a == c && a == d)
    return a;
  // Exposed contours and grass caps keep their own look.
  if ((!Blends(b) && u < 3) || (!Blends(c) && v < 3) || (!Blends(d) && u + v < 4) ||
      ((id == kMatGrass || BiomeRock(id)) && !Ground(cell(tx, ty - 1)) && (y & 15) < 6))
    return a;
  uint32_t h = Noise(x >> 2, y >> 2), j = Noise(x >> 1, y >> 1);
  int wx = 15 - 2 * u + dx * ((int)(h % 7) - 3 + (int)(j % 5) - 2);
  int wy = 15 - 2 * v + dy * ((int)((h >> 8) % 7) - 3 + (int)((j >> 8) % 5) - 2);
  wx = wx < 0 ? 0 : wx;
  wy = wy < 0 ? 0 : wy;
  int winner = a, best = -0x40000000;
  const int ts[4] = {a, b, c, d};
  for (int i = 0; i < 4; ++i) {
    int t = ts[i];
    if (i && (!Blends(t) || t == winner))
      continue;
    int s = (a == t ? (32 - wx) * (32 - wy) : 0) + (b == t ? wx * (32 - wy) : 0) + (c == t ? (32 - wx) * wy : 0) +
            (d == t ? wx * wy : 0) + OwMatDrawOf(t)->priority;
    if (i == 0 || s > best) {
      winner = t;
      best = s;
    }
  }
  return winner;
}

// World coordinates determine both the variant and the seam noise. The raw
// 3x3 neighbourhood determines occupancy, overhangs and blend families, even
// for the one-pixel rim (Field samples towards the centre at a shared edge).
// Material IDs select immutable decoded packs and palettes for this process.
typedef struct {
  int tx, ty;
  uint8_t materials[9];
  uint16_t pixels[16 * 16];
} TerrainCell;

static TerrainCell s_cache[32][128];  // Direct mapped by position, render only.

// Only skip validation for subsequent runs of a cell in the same draw.
// Standalone callers and the first run after a rollback always check the key.
static OwTerrainCellFn s_reader;
static uint8_t s_checked[32][128];

int OwTerrainBeginDraw(OwTerrainCellFn cell) {
  s_reader = cell;
  memset(s_checked, 0, sizeof(s_checked));
  return s_cache_enabled;
}

static void ComposeRun(OwTerrainCellFn cell, int wx, int wy, int n, uint16_t *out,
                       int id, int frame, int north, int blend) {
  int tx = wx >> 4, ty = wy >> 4;
  const uint8_t *own = s_px[id][frame];
  int ox = wx & 15, oy = wy & 15;
  for (int i = 0; i < n; ++i)
    out[i] = s_col[id][own[oy * 16 + ox + i]];  // s_col[][0] is 0: transparent
  if (!blend)
    return;
  int a = Family(id);
  int interior = OwBlobFrame(255, tx, ty);
  for (int i = 0; i < n; ++i) {
    int x = wx + i, y = wy, t = Field(cell, x, y);
    if (!out[i] || !Blends(t))
      continue;
    int l = Field(cell, x - 1, y), r = Field(cell, x + 1, y), up = Field(cell, x, y - 1), dn = Field(cell, x, y + 1);
    if (t == a && t == l && t == r && t == up && t == dn)
      continue;
    if ((id == kMatGrass || BiomeRock(id)) && !north && oy < 6)
      continue;
    if (t != a)
      out[i] = s_col[t][s_px[t][interior][oy * 16 + (x & 15)]];
    // Broken one-pixel contact rim in palette colours.
    int en = Blends(up) && up != t, el = Blends(l) && l != t, es = Blends(dn) && dn != t, er = Blends(r) && r != t;
    int dark = t == kMatStone || t == kMatMud || t == kMatIce;  // The rim of these is their shaded side.
    if ((en || el) && dark)
      out[i] = s_col[t][2];
    else if ((es || er) && !dark)
      out[i] = s_col[t][2];
    else if ((en || el) && Noise(x >> 1, y >> 1) % 3 != 0)
      out[i] = s_col[t][4];
  }
}

// Slide each column of the pack's continuous flat top down to the contact line.
void OwTerrainSlopeRun(int id, int slope, int wx, int wy, int n, uint16_t *out) {
  int frame = OwBlobFrame(0x6e, wx >> 4, wy >> 4);  // E S W SE SW.
  for (int i = 0; i < n; i++) {
    int x = (wx + i) & 15, y = (wy & 15) - OwSlopeDrop(slope, x);
    out[i] = y < 0 ? 0 : s_col[id][s_px[id][frame][y * 16 + x]];
  }
}

static int CopyRun(const TerrainCell *entry, int wx, int wy, int n, uint16_t *out) {
  memcpy(out, entry->pixels + (wy & 15) * 16 + (wx & 15), n * sizeof(*out));
  return 1;
}

// Ticket 129 stand-ins until 078. Original silhouettes using the grass
// pack palette. Empty pixels show the background through the tile.
static void FoliageRun(int id, int x, int y, int n, uint16_t *out) {
  static const char art[3][12][17] = {
    {
      "", "", "", "", "", "", "",
      "      7    7    ",
      "   7  76  76    ",
      "   67 66 76 7   ",
      "    67667666    ",
      "     666666     ",
    }, {
      "       11       ",
      "      1771      ",
      "       11       ",
      "       66       ",
      "       66  7776 ",
      "  7776 66 7766  ",
      "   6766666666   ",
      "    666666      ",
      "       66       ",
      "       66       ",
      "      7667      ",
      "     666666     ",
    }, {
      "      2222      ",
      "     277762     ",
      "   2277766622   ",
      "  277766667762  ",
      "  276666677662  ",
      " 27666766666662 ",
      " 26667776666762 ",
      " 26766666667762 ",
      " 26666676666662 ",
      "  266666666662  ",
      "   2226666222   ",
      "      2332      ",
    }
  };
  for (int i = 0; i < n; i++) {
    int c = y < 4 ? 0 : art[id - kMatTuft][y - 4][x + i];
    out[i] = c > ' ' ? s_col[kMatGrass][c - '0'] : 0;
  }
}

// Fixed silhouettes bypass the blob cache. Door halves and the wall seen
// through furniture depend on neighbours, and idle frames on the clock.
static int BlockRun(OwTerrainCellFn cell, int id, int wx, int wy, int n, uint32_t clock, uint16_t *out) {
  static const uint8_t art[] = {
    [kOwTorch] = kBlockTorch, [kMatCastleStone] = kBlockCastleStone,
    [kMatBench] = kBlockBench, [kMatFurnace] = kBlockFurnace, [kMatBrick] = kBlockBrick, [kMatGlass] = kBlockGlass,
    [kMatPlank] = kBlockPlank, [kMatRoof] = kBlockRoof, [kMatBackWall] = kBlockBackWall, [kMatDoor] = kBlockDoor, [kMatDoorShut] = kBlockDoor,
    [kMatBed] = kBlockBed, [kMatChest] = kBlockChest, [kMatVillageBench] = kBlockBench,
    [kMatStoneBrick] = kBlockStoneBrick, [kMatFence] = kBlockFence, [kMatLamp] = kBlockLamp, [kMatSign] = kBlockSign,
    [kMatRope] = kBlockRope, [kMatAnvil] = kBlockAnvil, [kMatPot] = kBlockPot, [kMatCharmTable] = kBlockCharmTable,
    [kMatTrough] = kBlockTrough, [kMatNest] = kBlockNest, [kMatBanner] = kBlockBanner,
  };
  if ((unsigned)id >= sizeof(art) || !art[id])
    return 0;
  int frame = art[id], tx = wx >> 4, ty = wy >> 4;
  if (OwDoor(id)) {
    if (OwDoor(cell(tx, ty + 1))) frame = kBlockDoorTop;
    else if (OwDoor(cell(tx, ty - 1))) frame = kBlockDoorBase;
  } else if (id == kOwTorch && (clock / 7 & 1)) {
    frame = kBlockTorchGlow;
  } else if (id == kMatFurnace && (clock / 9 & 1)) {
    frame = kBlockFurnaceGlow;
  } else if (id == kMatPot && (clock / 16 & 1)) {
    frame = kBlockPotSteam;
  }
  // The grid has just one material per cell. Continue adjacent wall boards
  // behind furniture, leaving windows and free-standing pieces transparent.
  int wall = -1;
  for (int i = 0; i < n; i++) {
    int x = (wx & 15) + i, y = wy & 15;
    int c = id != kMatDoor ? kBlockPixels[frame][y][x] : x < 4 ? kBlockPixels[frame][y][x * 5] : 0;  // Open: swung round, edge on.
    if (!c && id != kMatGlass) {
      if (wall < 0)
        wall = cell(tx, ty - 1) == kMatBackWall || cell(tx - 1, ty) == kMatBackWall ||
               cell(tx + 1, ty) == kMatBackWall || cell(tx, ty + 1) == kMatBackWall;
      if (wall) c = kBlockPixels[kBlockBackWall][y][x];
    }
    out[i] = kBlockColors[c];
  }
  return 1;
}

void OwWallRender(int wall, int rim, int wx, int wy, int n, uint16_t *out) {
  static const uint8_t art[] = {kBlockStoneWall, kBlockBrickWall, kBlockStoneBrickWall, kBlockSandWall, kBlockWindow};
  int frame = wall == kMatBackWall ? kBlockBackWall : art[wall - kOwItemStoneWall], y = wy & 15;
  for (int i = 0; i < n; i++) {
    int x = (wx & 15) + i;
    if (out[i]) continue;
    bool edge = wall != kOwItemWindow && ((x == 0 && rim & 1) || (x == 15 && rim & 2) || (y == 0 && rim & 4) || (y == 15 && rim & 8));
    out[i] = edge ? 0x8000 | 0x1c85 : kBlockColors[kBlockPixels[frame][y][x]];  // Coal dark.
  }
}

int OwTerrainRenderRun(OwTerrainCellFn cell, int wx, int wy, int n, uint32_t clock, uint16_t *out) {
  int tx = wx >> 4, ty = wy >> 4;
  TerrainCell *entry = &s_cache[ty & 31][tx & 127];
  uint8_t *checked = &s_checked[ty & 31][tx & 127];
  int same = entry->tx == tx && entry->ty == ty;
  if (same && *checked && cell == s_reader)
    return CopyRun(entry, wx, wy, n, out);
  int center = cell(tx, ty);
  if (BlockRun(cell, center, wx, wy, n, clock, out))
    return 1;
  if (OwFoliage(center) && OwTerrainRenderReady()) {
    FoliageRun(center, wx & 15, wy & 15, n, out);
    return 1;
  }
  int id = center;
  if (id == kOwTerrainOutOfRange)
    id = kMatStone;
  // The overhang is visual only. Neighbour reads work across chunk seams.
  if (id == kMatAir && (cell(tx - 1, ty) == kMatCap || cell(tx + 1, ty) == kMatCap))
    id = kMatCap;
  if (id <= kMatAir || (!OwNaturalMaterial(id) && id != kMatCap && id != kMatStalk && !BiomeRock(id)) ||
      !OwTerrainRenderReady())
    return 0;
  int north = cell(tx, ty - 1), e = cell(tx + 1, ty), s = cell(tx, ty + 1), w = cell(tx - 1, ty);
  int ne = cell(tx + 1, ty - 1), se = cell(tx + 1, ty + 1), sw = cell(tx - 1, ty + 1), nw = cell(tx - 1, ty - 1);
  // A rendered cell always has a nonzero centre or a neighbouring cap,
  // so a zero-initialized entry cannot match, even at (0, 0).
  *checked = s_cache_enabled && cell == s_reader;
  uint8_t materials[9] = {center, north, e, s, w, ne, se, sw, nw};
  if (s_cache_enabled && same && !memcmp(entry->materials, materials, sizeof(materials)))
    return CopyRun(entry, wx, wy, n, out);
  north = Ground(north);
  uint8_t mask = OwBlobMask(north, Ground(e), Ground(s), Ground(w), Ground(ne), Ground(se), Ground(sw), Ground(nw));
  if (id == kMatCap)
    mask = OwBlobMask(0, e == kMatCap || s == kMatStalk, 0, w == kMatCap || s == kMatStalk, 0, 0, 0, 0);
  int frame = OwBlobFrame(mask, tx, ty);
  int a = Family(id);
  int blend = 0;
  for (int i = 1; i < 9 && Blends(a); i++)
    blend |= Blends(Family(materials[i])) && Family(materials[i]) != a;
  if (!s_cache_enabled) {
    ComposeRun(cell, wx, wy, n, out, id, frame, north, blend);
    return 1;
  }
  entry->tx = tx;
  entry->ty = ty;
  memcpy(entry->materials, materials, sizeof(materials));
  for (int row = 0; row < 16; ++row)
    ComposeRun(cell, tx * 16, ty * 16 + row, 16, entry->pixels + row * 16, id, frame, north, blend);
  return CopyRun(entry, wx, wy, n, out);
}
