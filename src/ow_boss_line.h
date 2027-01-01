#ifndef OW_BOSS_LINE_H
#define OW_BOSS_LINE_H

// One line of the overlay the bosses are drawn on. Shared by ow_boss_game.c and ow_side_game.c.
#include "snes/ppu.h"

typedef struct Line { Ppu *ppu; uint32_t *out; int y; } Line;  // y: window px.

static inline void Dot(const Line *l, int x, uint32_t rgb) {
  Ppu *ppu = l->ppu;
  if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
      ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)  // Players, enemies and front tiles stay in front.
    return;
  l->out[x] = ppu->brightnessMult[rgb >> 19 & 31] << 16 | ppu->brightnessMult[rgb >> 11 & 31] << 8 | ppu->brightnessMult[rgb >> 3 & 31];
}

void OwBossRushLine(const Line *l, int x, int y, int dir, int timer);

#endif
