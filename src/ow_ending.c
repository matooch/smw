#include "ow_ending.h"
#include <stdbool.h>
#include <stdlib.h>

typedef struct { int n; uint32_t c[6]; } Ramp;  // Dark to light.

static unsigned Hash(int x, int y) {
  unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
  h = (h ^ h >> 13) * 1274126177u;
  return h ^ h >> 16;
}

static int Mod(int x, int n) { return (x % n + n) % n; }
static int Div(int x, int n) { return (x - Mod(x, n)) / n; }
static int Arc(int x, int period, int high) { return high * 4 * Mod(x, period) * (period - Mod(x, period)) / (period * period); }  // Humps side by side.
static int Swell(int x, int period, int high) { return Arc(x, period / 2, Mod(x, period) < period / 2 ? high : -high) / 2; }  // Up and down.

// v: 16 to a step, dithered in between.
static uint32_t Shade(const Ramp *r, int v, int x, int y) {
  static const uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  v = (v + kBayer[y & 3][x & 3]) >> 4;
  return r->c[v < 0 ? 0 : v >= r->n ? r->n - 1 : v];
}

static int Glow(int dx, int dy, int radius, int bright) {  // bright in the middle, 0 at the radius.
  int d = dx * dx + dy * dy;
  return d < radius * radius ? bright * (radius * radius - d) / (radius * radius) : 0;
}

// Dressed stone in rows of w x h: 1 along its lit edge, -1 in the joint, 0 inside.
static int Block(int x, int y, int w, int h) {
  x = Mod(x + (Div(y, h) & 1) * w / 2, w), y = Mod(y, h);
  return !x || !y ? -1 : x == 1 || y == 1 ? 1 : 0;
}

static const Ramp kRock = {5, {0xff1c1020, 0xff35202e, 0xff55323a, 0xff8a4a3c, 0xffd97a3c}};
static const Ramp kLava = {5, {0xff8c1c18, 0xffc83a18, 0xfff07018, 0xfffcb030, 0xfffff0a0}};
static const Ramp kCave = {5, {0xff180c1c, 0xff38141f, 0xff64201f, 0xffa03a20, 0xffe07028}};

static uint32_t Lava(int x, int y) {
  int shore = 152 + Arc(x, 74, 3), roof = 26 + Arc(x + 11, 58, 42) + Arc(x, 23, 9) + (int)(Hash(Div(x, 3), 1) % 4);
  int side = abs(x - 128) - 100 - Arc(y + 20, 90, 14) + (y > 110 ? (110 - y) / 3 : 0);
  if (side > 0 && y < shore + 2) return Shade(&kRock, (side < 3 ? 62 : 38 - side / 2) + Block(x, y, 22, 15) * 9 + (int)(Hash(x, y) % 5), x, y);
  if (y < roof) return Shade(&kRock, (roof - y < 3 ? 58 : 34 - (roof - y) / 2) + (int)(Hash(Div(x, 2), Div(y, 2)) % 10), x, y);
  if (y >= shore) {
    int island = 26 - abs(x - 128) - (y - shore) / 2;
    if (y == shore) return kLava.c[4];
    if (island > 0 && y < shore + 9) return Shade(&kRock, 40, x, y);
    return Shade(&kLava, 62 - (y - shore) * 3 / 4 + Arc(x + y * 3, 46, 12) - (Hash(Div(x + y, 7), Div(y, 4)) % 5 ? 0 : 16), x, y);
  }
  int up = shore - y, bowl = abs(x - 128);
  if (up < 30 && bowl < 7 + abs(up - 14) / 3 + (up > 24 ? 5 : 0)) return Shade(&kRock, (x < 125 ? 58 : 40) - (up & 7 ? 0 : 12), x, y);  // The hearth, and its fire.
  int fire = 11 - (up - 30) * (up - 30) / 150 - bowl + (Mod(Div(y, 3), 3) - 1) * 2;
  if (up >= 30 && up < 70 && fire > 0) return Shade(&kLava, 34 + fire * 4, x, y);
  if (Hash(x, y) % 431 == 0) return kLava.c[3];  // Embers.
  return Shade(&kCave, 40 - up / 4 + Glow(x - 128, y - 100, 90, 34), x, y);
}

static const Ramp kBrick = {6, {0xff100e20, 0xff241d3c, 0xff3f3058, 0xff6b4a5e, 0xffa87650, 0xffe8b868}};
static const Ramp kWood = {4, {0xff2a1826, 0xff553028, 0xff8c5434, 0xffc88a4c}};

static uint32_t Cellar(int x, int y) {
  int u = Mod(x, 74) - 37, light = 14 + Glow(u, y - 78, 66, 62), arch = y < 62 ? 27 - (62 - y) * (62 - y) / 34 : 27;
  if (y < 64 && y > 20 && abs(u) < 1) return kWood.c[2];  // Its chain.
  if (abs(u) < 8 && y >= 64 && y < 90) {  // The lamp.
    if (y < 68) return abs(u) < 3 + (y - 64) ? kWood.c[3] : kBrick.c[4];
    if (y > 86 || abs(u) == 7 || (abs(u) == 3 && y < 72)) return kWood.c[y > 86 ? 1 : 2];
    return Shade(&kLava, 46 + Glow(u, y - 79, 9, 26), x, y);
  }
  if (y >= 178) return Shade(&kWood, light / 2 + (Mod(y - 178, 12) ? 12 : -8) + (Mod(x + Div(y - 178, 12) * 29, 58) ? 0 : -14), x, y);
  int cask = Mod(x, 148) - 37, high = 178 - y;
  if (cask > -20 && cask < 20 && high < 34 && high > 0) {  // Casks under every second lamp.
    int bulge = 17 + Arc(high, 34, 3);
    if (abs(cask) < bulge) return high % 14 == 7 ? kBrick.c[2] : Shade(&kWood, light / 2 + 20 - cask / 2 - (Mod(cask, 6) ? 0 : 14), x, y);
  }
  if (abs(u) < arch && y > 32 && y < 178) return Shade(&kBrick, light - 12 + 4 * Block(x, y, 12, 8), x, y);
  if (abs(u) < arch + 5 && y > 27) return Shade(&kBrick, light + (Mod(y, 13) ? 14 : -4), x, y);
  return Shade(&kBrick, light + 6 * Block(x, y, 18, 10), x, y);
}

static const Ramp kSea = {6, {0xff102a58, 0xff184880, 0xff2470a8, 0xff3c9cc8, 0xff78cce0, 0xffd8f8e8}};
static const Ramp kWall = {5, {0xff1c3450, 0xff34566c, 0xff5c8088, 0xff98b498, 0xffe0e8b0}};
static const Ramp kGreen = {5, {0xff143c30, 0xff1f6438, 0xff3c943c, 0xff78c448, 0xffd0ec78}};

static bool Walled(int cx, int cy) { return cy > 6 || (cy > 1 && ((cx & 1) ? (cy & 1) || Hash(cx, cy) % 3 == 0 : (cy & 1) && Hash(cx, cy) % 3 == 0)); }

static uint32_t Maze(int x, int y) {
  static const char *const kFish[] = {"..###..#", ".#####.#", "##o#####", ".#####.#", "..###..#"};
  static const int16_t kShoal[][2] = {{38, 82}, {58, 90}, {150, 146}, {214, 92}, {196, 84}, {98, 30}};
  int sun = Mod(x + y / 2, 88), beam = sun < 30 ? 15 : sun < 36 ? 7 : 0, light = 70 - y / 4 + beam;
  if (y < 14) return Shade(&kSea, 84 - (y == 12 + Arc(x, 32, 2) ? 0 : 16), x, y);  // The surface.
  int cx = Div(x, 28), cy = Div(y, 28), top = Mod(y, 28);
  if (Walled(cx, cy)) {
    if (!Walled(cx, cy - 1) && top < 4 + (int)(Hash(Div(x, 3), cy) % 4)) return Shade(&kGreen, 30 + beam - top * 4 + 16, x, y);
    return Shade(&kWall, light * 3 / 4 - 6 + 12 * Block(x, y, 14, 9) + (int)(Hash(x, y) % 6), x, y);
  }
  if (Walled(cx, cy + 1) && Hash(cx, cy) % 3) {  // Reeds, with their feet on the wall.
    int stem = Mod(x, 7) - 3 - (Arc(y, 26, 4) - 2);
    if (abs(stem) < (top > 10) + 1 && top > 2 + (int)(Hash(Div(x, 7), cy) % 14)) return Shade(&kGreen, 26 + beam + (28 - top) + stem * 6, x, y);
  }
  for (int i = 0; i < 6; i++) {
    int fx = Mod(x, 256) - kShoal[i][0], fy = y - kShoal[i][1];
    if (fx < 0 || fx >= 8 || fy < 0 || fy >= 5 || kFish[fy][i & 1 ? 7 - fx : fx] == '.') continue;
    return kFish[fy][i & 1 ? 7 - fx : fx] == 'o' ? 0xff102038 : fy < 2 ? 0xffffc060 : 0xfff07838;
  }
  if (Hash(Div(x, 2), Div(y, 2)) % 307 == 0) return kSea.c[5];
  return Shade(&kSea, light, x, y);
}

static const Ramp kEarth = {4, {0xff24141c, 0xff3c2224, 0xff5c3630, 0xff7c4c38}};
static const Ramp kBark = {5, {0xff38201c, 0xff643c28, 0xff94603a, 0xffc89058, 0xfff0c888}};

static uint32_t Roots(int x, int y) {
  static const struct { int16_t at, period, high; uint8_t thick; int8_t lean; } kRoot[] = {{52, 250, 62, 13, 0}, {116, 330, -76, 16, 2}, {186, 210, 34, 10, -1}};
  uint32_t bark = 0;
  for (int i = 0; i < 3; i++) {
    int from = x + 60 * i, mid = kRoot[i].at + Swell(from, kRoot[i].period, kRoot[i].high) + (x - 128) * kRoot[i].lean / 12;
    int spot = Div(x + i * 9, 26), lx = Mod(x + i * 9, 26) - 13;  // Leaves in tufts, over and under it by turns.
    if (Hash(spot, i) % 5) {
      int ax = 13 - lx + x, up = spot & 1 ? 1 : -1;
      int leaf = kRoot[i].at + Swell(ax - 13 + 60 * i, kRoot[i].period, kRoot[i].high) + (ax - 141) * kRoot[i].lean / 12 + up * (kRoot[i].thick + 5);
      int dy = y - leaf, r = 9 + Hash(spot, i + 9) % 4, d = lx * lx + dy * dy * 2;
      if (d < 7 && Hash(spot, i + 20) % 2 == 0) return d < 2 ? 0xffffe070 : 0xffff98b8;  // In flower.
      if (d < r * r + (int)(Hash(Div(x, 2), Div(y, 2)) % 24)) return Shade(&kGreen, 38 - lx * 2 - dy * 3 + (int)(Hash(Div(x, 3), Div(y, 3)) % 14), x, y);
    }
    int d = y - mid;
    if (!bark && abs(d) < kRoot[i].thick) bark = Shade(&kBark, 36 - d * 34 / kRoot[i].thick - (Mod(d + Arc(x, 40, 5), 6) ? 0 : 14), x, y);
  }
  if (bark) return bark;
  int hair = Mod(x, 19) - 9 - (Arc(y, 44, 7) - 3);
  if (!hair && Hash(Div(x, 19), Div(y, 22)) % 3) return kBark.c[1];
  if (Hash(Div(x, 11), Div(y, 8)) % 9 == 0 && Mod(x, 11) > 1 && Mod(y, 8) > 1) return kEarth.c[Mod(y, 8) == 2 ? 3 : 2];
  return Shade(&kEarth, 14 + Glow(Mod(x, 256) - 128, y - 90, 170, 20) + (int)(Hash(x, y) % 8), x, y);
}

static const Ramp kSky = {6, {0xff30407c, 0xff6858a0, 0xffb870a8, 0xfff09890, 0xffffc480, 0xfffff0b0}};
static const Ramp kPlaster = {3, {0xffa87868, 0xffe8c098, 0xfffff0d0}};
static const Ramp kRoof = {4, {0xff582038, 0xff983840, 0xffd86048, 0xffffa068}};

static uint32_t Dawn(int x, int y) {
  static const struct { int16_t x, half, floor; } kHouse[] = {{38, 24, 184}, {112, 20, 178}, {218, 27, 186}};
  int wood = 168 + Arc(x + 40, 190, -14), far = 152 - Arc(x + 30, 210, 44) + Arc(x, 60, 5);
  for (int i = 0; i < 3; i++) {
    int u = x - kHouse[i].x, up = kHouse[i].floor - y, half = kHouse[i].half;
    if (up < 0 || abs(u) > half + 6) continue;
    if (up < 26 && abs(u) <= half) {
      if (up < 17 && abs(u + half / 3) < 5) return abs(u + half / 3) == 4 || up == 16 ? kWood.c[0] : u + half / 3 == 2 && up == 8 ? 0xffffe070 : kWood.c[1];
      if (up > 9 && up < 20 && abs(u - half / 2) < 5) return abs(u - half / 2) == 4 || u == half / 2 || up == 14 || up == 10 || up == 19 ? kWood.c[1] : 0xffffe890;
      if (abs(u) > half - 3 || up > 23) return kWood.c[abs(u) == half ? 0 : 2];
      return Shade(&kPlaster, 14 + u * 14 / half + 4, x, y);  // The sun is on the right.
    }
    int slope = (up - 22) * (half + 6) / 28;
    if (up >= 22 && up < 50 && abs(u) <= half + 6 - slope)
      return up == 22 || abs(u) > half + 4 - slope ? kRoof.c[0] : Shade(&kRoof, 22 + u * 20 / half + (Mod(up, 5) ? 6 : -10) + (Mod(u + up / 5 * 4, 8) ? 0 : -8), x, y);
    if (up >= 36 && up < 56 && abs(u + half / 2) < 4) return u + half / 2 > 0 ? kPlaster.c[0] : kWood.c[1];
  }
  int tree = x - 166, leaf = y - 128;  // The old tree in the square.
  if (abs(tree) < 5 + (y > 174 ? y - 174 : 0) && y > 140 && y < 182) return Shade(&kBark, 20 + tree * 5, x, y);
  if (tree * tree + leaf * leaf * 3 / 2 < 560 + (int)(Hash(Div(x, 3), Div(y, 3)) % 160)) return Shade(&kGreen, 32 + tree - leaf + (int)(Hash(Div(x, 4), Div(y, 3)) % 18), x, y);
  if (y >= wood + 8) {
    int path = abs(x - 128 - (y - 224) / 2) - (y - 150);
    if (y > 184 && path < 0) return Shade(&kPlaster, 10 + (Hash(Div(x, 3), Div(y, 2)) % 4 ? 0 : -10) + (path > -3 ? -12 : 0), x, y);
    return Shade(&kGreen, y < wood + 10 ? 60 : 42 - (y - wood) / 3 + (Hash(Div(x, 2), y) % 7 ? 0 : 14), x, y);
  }
  if (y >= far) return Shade(&(Ramp){3, {0xff38386c, 0xff584c80, 0xff906898}}, (y < far + 3 ? 34 : 24) - (y - far) / 4, x, y);
  int sx = x - 176, sy = y - 128, sun = sx * sx + sy * sy;
  if (sun < 420) return sun < 330 ? 0xfffffbd8 : 0xffffe898;
  for (int i = 0; i < 4; i++) {
    int cloud = Mod(x + 90 * i, 330) - 70 * i - 40, base = 26 + 19 * i;
    if (cloud > 0 && cloud < 84 && y <= base && base - y < 2 + Arc(cloud, 21, 4) + Arc(cloud, 84, 6)) return base - y < 2 ? 0xffc87898 : 0xffffc8a8;
  }
  if (y < 44 && Hash(x, y) % 601 == 0) return 0xffe8e0f0;
  return Shade(&kSky, y / 2 + Glow(sx, sy, 110, 34), x, y);
}

uint32_t OwEndingPixel(int picture, int x, int y) {
  return picture == 0 ? Lava(x, y) : picture == 1 ? Cellar(x, y) : picture == 2 ? Maze(x, y) : picture == 3 ? Roots(x, y) : Dawn(x, y);
}
