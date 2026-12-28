#include "ow_egg.h"
#include "ow_fort.h"
#include "ow_gen2.h"
#include "ow_rng.h"
#include "ow_world.h"

// Rows 128 to 191, under the hills and above the outposts.
static bool Find(uint64_t seed, int *x, int *y) {
  uint8_t t[kOwChunk][kOwChunk];
  for (int i = 0; i < 1000; i++) {
    uint32_t h = OwHash3(seed + 171, i, 2);
    int cx = (int)(h % 35) - 17, cy = 4 + (h >> 8) % 2, c = 1 + (h >> 16) % (kOwChunk - 2), sx, sy;
    OwGenChunk(seed, cx, cy, t);
    for (int r = 2; r < kOwChunk - 1; r++) {
      if (t[r][c] || t[r - 1][c] || t[r - 2][c] || t[r][c - 1] || t[r][c + 1] || OwPassable(t[r + 1][c]) || OwLiquid(t[r + 1][c])) continue;
      *x = cx * kOwChunk + c, *y = cy * kOwChunk + r;
      if (*y < OwSurface2(seed, *x) + 8 || OwCaveCoinBlock(seed, *x, *y - 1)) continue;
      if (!OwFortAt(seed, *x, *y, &sx, &sy) && !OwFortAt(seed, *x, *y + 1, &sx, &sy) && !OwFortShaft(seed, *x, *y) &&
          !OwShaftNear(seed, *x, 5)) return true;
    }
  }
  return false;
}

bool OwEggChest(uint64_t seed, int *x, int *y) {
  static OW_THREAD_LOCAL struct { uint64_t seed; int x, y, width; bool valid, found; } memo;  // Pure, as ow_village.c keeps its outposts.
  if (!memo.valid || memo.seed != seed || memo.width != OwWorldWidth(OwWorldRules())) {
    memo.width = OwWorldWidth(OwWorldRules());
    memo.found = Find(seed, &memo.x, &memo.y);
    memo.seed = seed, memo.valid = true;
  }
  *x = memo.x, *y = memo.y;
  return memo.found;
}
