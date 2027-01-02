// Original scenery for the open-world fights. All colors are direct BGR555.
// Stock rooms are one screen. Root Fort uses pixels from the room's left
// edge and the height above its floor, so split views share the same picture.
#ifndef OW_BOSS_BACK_H
#define OW_BOSS_BACK_H
#include <stdlib.h>
#include <stdint.h>
#include "ow_rng.h"

#define INK(r, g, b) (0x8000 | (b) << 10 | (g) << 5 | (r))

// Spore Keep. Tall, drooping spotted caps, with fluted gills below the rim.
static uint16_t SporeBack(int x, int y) {
  int col = (x + 16) >> 6, u = ((x + 16) & 63) - 32;
  int v = y - (col & 1 ? 88 : 44) - (col & 2 ? 14 : 0);
  int d = u * u + v * v;
  if (v >= 0 && abs(u) < 6 + v / 29)
    return u < -3 ? INK(7, 7, 10) : u < 2 ? INK(5, 5, 8) : INK(3, 3, 6);
  if (abs(u) <= 28 && v >= -28) {
    int rim = u * u / 64;
    if (v >= rim && v < 8 + rim / 2)
      return v == rim || (abs(u) + v / 2) % 5 == 0 ? INK(4, 3, 7) : INK(8, 6, 9);
    if (v < rim && (v >= 0 || d < 800)) {
      if ((u + 11) * (u + 11) + (v + 14) * (v + 14) < 31 ||
          (u - 14) * (u - 14) + (v + 6) * (v + 6) < 18)
        return INK(10, 8, 12);
      return v == rim - 1 ? INK(3, 2, 6) : d < 625 && u < 10 ? INK(8, 4, 9) : INK(6, 3, 8);
    }
  }
  return y < 100 ? INK(2, 2, 5) : INK(3, 3, 6);
}

// The drawbridge gate. Seven narrow, recessed keyholes in a banded portcullis.
static uint16_t GateBack(int x, int y) {
  int u = ((x + 16) & 31) - 16, v = y - 73;
  int a = abs(u);
  if (a >= 13) return a == 13 ? INK(6, 5, 7) : INK(2, 2, 4);
  if (x >= 16 && x < 240 && abs(v) < 22) {
    if (u * u + v * v < 36 || (v > 0 && v < 14 && a <= 2 + v / 5)) return INK(1, 1, 3);
    if (a + abs(v) < 27 && a <= 10)
      return u == -10 || v == -21 ? INK(9, 6, 6) : INK(6, 4, 5);
  }
  return (y & 31) < 2 ? INK(2, 2, 4) : y < 125 ? INK(4, 3, 5) : INK(6, 3, 5);
}

// Cloud Tower. Banks of clouds seen through a high arcade.
static uint16_t CloudBack(int x, int y) {
  int u = (x & 63) - 32, v = y < 54 ? 54 - y : 0;
  int d = u * u + v * v;
  if (d >= 676) return d < 784 ? INK(8, 9, 13) : INK(4, 5, 9);
  int a = ((x + 9) & 31) - 16, b = ((x + 27) & 63) - 32;
  int bank = 64 + a * a / 22 + b * b / 36;
  if (y < bank) return y < 49 ? INK(4, 6, 11) : INK(5, 8, 13);
  return y < bank + 3 ? INK(11, 13, 16) : y < bank + 14 ? INK(9, 11, 15) : INK(7, 9, 13);
}

// Magma Citadel. Basalt columns with reflected furnace light in the gaps.
static uint16_t MagmaBack(int x, int y) {
  int u = x & 31, v = y + ((x >> 5) * 13 & 31);
  int seam = (v + abs(u - 16) / 3) & 31;
  if (u < 4 + (seam < 12 ? 2 : 0))
    return y < 49 ? INK(6, 3, 5) : y < 78 ? INK(10, 5, 5) : INK(14, 7, 5);
  if (!seam || u >= 26) return INK(3, 2, 4);
  if (u < 7 || seam == 31) return INK(8, 5, 6);
  return u < 15 ? INK(6, 4, 6) : INK(5, 3, 5);
}

// Distant turrets against a violet dusk. Only the far windows catch the sun.
static uint16_t RoofBack(int x, int y) {
  static const int top[] = {96, 123, 142, 113};
  int u = (x & 63) - 32, v = y - top[(x >> 6) & 3];
  if (abs(u) < 17 && v >= 2 * abs(u)) {
    if (v < 34) return u < 0 ? INK(5, 4, 8) : INK(3, 3, 6);
    if ((v & 15) < 6 && (u & 7) < 3) return INK(9, 6, 8);
    return u < -8 ? INK(4, 3, 6) : INK(2, 2, 5);
  }
  // One pinprick per patch of sky, with gaps between the constellations.
  if (y < 110) {
    uint32_t star = OwHash3(293, x >> 5, y >> 5);
    if ((star & 7) < 5 && (x & 31) == (star >> 8 & 31) && (y & 31) == (star >> 16 & 31))
      return INK(8, 8, 12);
  }
  int dx = x - 60, dy = y - 65;
  if (dx * dx + dy * dy < 361 && (dx - 8) * (dx - 8) + (dy + 5) * (dy + 5) >= 324)
    return INK(11, 10, 15);
  return y < 52 ? INK(2, 2, 5) : y < 96 ? INK(4, 3, 8) : y < 132 ? INK(6, 4, 9) : INK(9, 5, 9);
}

// Root Fort. Bent trunks with forks, bark ridges and overlapping leaf clusters.
static uint16_t RootBack(int x, int h) {
  int col = x >> 6, u = (x & 63) - 32;
  if (col & 1) u = -u;
  u += h / 5 - 9;
  int a = ((x + 5) & 31) - 16, b = ((x + 19) & 63) - 32;
  int leaves = 78 + a * a / 24 + b * b / 55 + (col & 2 ? 10 : 0);
  if (h > leaves) return h < leaves + 3 ? INK(2, 4, 4) : h < leaves + 13 ? INK(5, 8, 6) : INK(4, 6, 5);
  if (h > 46 && abs(u - (h - 46) / 2) < 5) return INK(5, 4, 4);
  int w = 7 + (col & 3) + (h < 28 ? (28 - h) / 3 : 0);
  if (abs(u) < w) return u < 3 - w ? INK(9, 7, 5) : u > 3 || (u + h / 13) % 6 == 0 ? INK(4, 3, 4) : INK(7, 5, 4);
  return h < 26 - a * a / 24 + b * b / 72 ? INK(4, 7, 5) : INK(6, 10, 9);
}

#undef INK
#endif
