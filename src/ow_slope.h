#ifndef OW_SLOPE_H
#define OW_SLOPE_H

#include "ow_gen2.h"

// A dry, one-row step. The caller verifies the three surface heights
// and that the 3x3 neighbourhood still matches generation.
static inline int OwSlopeShape(int tile, int above, int below, int left, int right, int sw, int se) {
  if ((tile != kMatGrass && tile != kMatSand) || above != kMatAir ||
      below != (tile == kMatGrass ? kMatDirt : kMatSand)) return 0;
  if (left == tile && right == kMatAir && se == tile) return 1;
  if (right == tile && left == kMatAir && sw == tile) return -1;
  return 0;
}

// Pixel distance below the high edge, matching stock profiles 12 and 13.
static inline int OwSlopeDrop(int slope, int px) {
  return slope > 0 ? px & 15 : 15 - (px & 15);
}

#endif
