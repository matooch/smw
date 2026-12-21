#include "ow_terrain_render.h"
#include "ow_terrain_pack.h"
#include <string.h>

enum { kGrass = 1, kDirt = 2, kStone = 3, kPacks = 4 };

static int s_state;  // 0 untried, 1 ready, -1 failed
static uint8_t s_px[kPacks][OW_TERRAIN_FRAMES][256];  // pixel indices 0..7 of each 16x16 frame
static uint16_t s_col[kPacks][8];                     // 0x8000 | BGR555; [0] unused
static const uint8_t *s_mask;

static uint32_t Noise(int x, int y) {
  uint32_t h = (uint32_t)x * 0x1f123bb5u ^ (uint32_t)y * 0x5f356495u;
  h = (h ^ (h >> 16)) * 0x7feb352du;
  return h ^ (h >> 15);
}

static int Natural(int id) { return id >= kGrass && id <= kStone; }
static int Family(int id) { return id == kGrass ? kDirt : id; }  // Grass shares dirt's body.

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
  static const char *const kNames[kPacks] = {NULL, "grass", "dirt", "stone"};
  if (s_state)
    return s_state > 0;
  s_state = -1;
  s_mask = OwTerrainMaskToFrame();
  for (int k = kGrass; k < kPacks; ++k) {
    const OwTerrainPackData *p = OwTerrainPack(kNames[k]);
    if (!p || !s_mask)
      return 0;
    for (int i = 0; i < 7; ++i)
      s_col[k][i + 1] = 0x8000 | p->palette[i];
    for (int f = 0; f < OW_TERRAIN_FRAMES; ++f)
      for (int q = 0; q < 4; ++q) {  // TL, BL, TR, BR
        uint16_t w = p->frames[f * 4 + q];
        DecodeTile(p->tiles + 24 * (w & 0x3fff), w >> 14 & 1, w >> 15 & 1,
                   &s_px[k][f][(q & 1) * 8 * 16 + (q >> 1) * 8]);
      }
  }
  s_state = 1;
  return 1;
}

static int Fam(OwTerrainCellFn cell, int tx, int ty, int self) {
  int v = cell(tx, ty);
  return v == kOwTerrainOutOfRange ? self : Family(v);  // Out of range: no look of its own.
}

// blend.js field(): the material family that owns native pixel (x, y).
static int Field(OwTerrainCellFn cell, int x, int y) {
  int tx = x >> 4, ty = y >> 4, id = cell(tx, ty);
  if (id == kOwTerrainOutOfRange)
    id = kStone;
  int a = Family(id);
  if (!Natural(id))
    return a;
  int dx = (x & 15) < 8 ? -1 : 1, dy = (y & 15) < 8 ? -1 : 1;
  int u = (x & 15) < 15 - (x & 15) ? (x & 15) : 15 - (x & 15), v = (y & 15) < 15 - (y & 15) ? (y & 15) : 15 - (y & 15);
  int b = Fam(cell, tx + dx, ty, a), c = Fam(cell, tx, ty + dy, a), d = Fam(cell, tx + dx, ty + dy, a);
  if (a == b && a == c && a == d)
    return a;
  // Exposed contours and grass caps keep their own look.
  if ((!Natural(b) && u < 3) || (!Natural(c) && v < 3) || (!Natural(d) && u + v < 4) ||
      (id == kGrass && !cell(tx, ty - 1) && (y & 15) < 6))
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
    if (i && (!Natural(t) || t == winner))
      continue;
    int s = (a == t ? (32 - wx) * (32 - wy) : 0) + (b == t ? wx * (32 - wy) : 0) + (c == t ? (32 - wx) * wy : 0) +
            (d == t ? wx * wy : 0) + (t == 2 ? 80 : t == 3 ? -50 : 0);
    if (i == 0 || s > best) {
      winner = t;
      best = s;
    }
  }
  return winner;
}

int OwTerrainRenderRun(OwTerrainCellFn cell, int wx, int wy, int n, uint16_t *out) {
  int tx = wx >> 4, ty = wy >> 4, id = cell(tx, ty);
  if (!Natural(id) && id != kOwTerrainOutOfRange)
    return 0;
  if (id == kOwTerrainOutOfRange)
    id = kStone;
  if (!OwTerrainRenderReady()) {
    for (int i = 0; i < n; ++i)
      out[i] = 0;
    return 1;
  }
  static const int kDx[8] = {0, 1, 0, -1, 1, 1, -1, -1}, kDy[8] = {-1, 0, 1, 0, -1, 1, 1, -1};  // N E S W NE SE SW NW
  int mask = 0, uniform = 1, a = Family(id);
  for (int i = 0; i < 8; ++i) {
    int v = cell(tx + kDx[i], ty + kDy[i]);
    mask |= (v != 0) << i;  // Solid joins any solid; out of range counts as solid.
    if (Natural(v) && Family(v) != a)
      uniform = 0;
  }
  int variant = (int)(Noise(tx, ty) % 3), frame = s_mask[mask] + 47 * variant;
  int interior = s_mask[255] + 47 * variant;
  const uint8_t *own = s_px[id][frame];
  int ox = wx & 15, oy = wy & 15;
  for (int i = 0; i < n; ++i)
    out[i] = s_col[id][own[oy * 16 + ox + i]];  // s_col[][0] is 0: transparent
  if (uniform)
    return 1;
  for (int i = 0; i < n; ++i) {
    int x = wx + i, y = wy, t = Field(cell, x, y);
    if (!Natural(t))
      continue;
    int l = Field(cell, x - 1, y), r = Field(cell, x + 1, y), up = Field(cell, x, y - 1), dn = Field(cell, x, y + 1);
    if (t == a && t == l && t == r && t == up && t == dn)
      continue;
    if (id == kGrass && !cell(tx, ty - 1) && oy < 6)
      continue;
    if (t != a)
      out[i] = s_col[t][s_px[t][interior][oy * 16 + (x & 15)]];
    // Broken one-pixel contact rim in palette colours.
    int en = Natural(up) && up != t, el = Natural(l) && l != t, es = Natural(dn) && dn != t, er = Natural(r) && r != t;
    if ((en || el) && (t == kStone))
      out[i] = s_col[t][2];
    else if ((es || er) && t != kStone)
      out[i] = s_col[t][2];
    else if ((en || el) && Noise(x >> 1, y >> 1) % 3 != 0)
      out[i] = s_col[t][4];
  }
  return 1;
}
