// Drawing Yoshis (ticket 171a), only a picture. Eggs and babies are our own; a grown one is drawn from the player's data as it is
// in memory, with the palette rows the original gives the four colors.
#include "ow_yoshi_game.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "common_rtl.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/ppu.h"

#include "assets/art/yoshis.inc"

enum { kEggRows = 12 };  // The rest of it is in the nest.

typedef struct Line { Ppu *ppu; uint32_t *line; int y; } Line;

static void Dot(const Line *l, int x, uint32_t rgb) {
  Ppu *ppu = l->ppu;
  if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight || ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)
    return;
  l->line[x] = ppu->brightnessMult[rgb >> 19 & 31] << 16 | ppu->brightnessMult[rgb >> 11 & 31] << 8 | ppu->brightnessMult[rgb >> 3 & 31];
}

static void Art(const Line *l, int left, int row, int art, const OwYoshi *a) {
  for (int c = 0; c < 16; c++) {
    int ink = kYoshiArt[art][row][a->stage == kYoshiBaby && a->facing_left ? 15 - c : c];
    if (ink) Dot(l, left + c, kYoshiInk[a->color % kYoshiColors][ink]);
  }
}

// It rocks now and then, more on its last day and without a pause at the end.
static int Tilt(const OwYoshi *a) {
  uint32_t due = a->born * kOwDayFrames, left = due > g_ow.clock ? due - g_ow.clock : 0;
  uint32_t t = (g_ow.clock + a->id * 53) % (left > kOwDayFrames ? 420 : left > 1800 ? 180 : 48);
  static const int8_t rock[8] = {1, 1, 0, -1, -1, 0, 0, 0};
  return t < 48 ? rock[t / 3 % 8] : 0;
}

static void DrawGrown(const Line *l, const OwYoshi *a, int x, int y) {
  static const uint8_t walk[4] = {0, 1, 2, 1};
  static const uint8_t row[kYoshiColors] = {5, 4, 3, 2};  // Green, red, blue, yellow.
  int pose = a->vy ? 2 : a->walking ? walk[a->x / 4 & 3] : a->place == kYoshiAtHome && OwIsNight(g_ow.clock) ? 4 : 0;
  const uint16 *colors = l->ppu->cgram + 0x80 + row[a->color % kYoshiColors] * 16;
  for (int body = 1; body >= 0; body--) {
    int dx, dy;
    const uint8 *gfx = SmwYoshiTile(pose, body, &dx, &dy);
    int r = l->y - (y - 32 + dy);
    if (r < 0 || r >= 16) continue;
    gfx += (r & 8 ? 512 : 0) + (r & 7) * 2;
    for (int c = 0; c < 16; c++) {
      int from = a->facing_left ? c : 15 - c, shift = 7 - (from & 7);
      const uint8 *p = gfx + (from >> 3) * 32;
      int ink = (p[0] >> shift & 1) | (p[1] >> shift & 1) << 1 | (p[16] >> shift & 1) << 2 | (p[17] >> shift & 1) << 3;
      uint32_t bgr = colors[ink];
      if (ink) Dot(l, x - 8 + (a->facing_left ? -dx : dx) + c, (bgr & 31) << 19 | (bgr >> 5 & 31) << 11 | (bgr >> 10 & 31) << 3);
    }
  }
}

void OwYoshiDrawLine(Ppu *ppu, uint32_t *line, int y) {
  if (g_ow.arena || misc_game_mode != 20) return;
  Line l = {ppu, line, y + (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y)};
  for (int i = 0; i < kYoshiMax; i++) {
    const OwYoshi *a = &g_ow.yoshis.rec[i];
    if (!OwYoshiAlive(a) || a->place == kYoshiRidden) continue;
    int foot = a->y - g_ow.window_y0 * 16;
    if (l.y >= foot || l.y < foot - 34) continue;
    int64_t left = (int64_t)a->x - (int64_t)g_ow.window_x0 * 16 - (int16)mirror_current_layer1_xpos;
    if (left < -200 || left > 456) continue;
    if (a->stage == kYoshiGrown) {
      DrawGrown(&l, a, (int)left, foot);
    } else if (a->stage == kYoshiBaby) {
      if (l.y >= foot - 16) Art(&l, (int)left - 8, l.y - (foot - 16), a->walking && (a->x & 4) ? kYoshiArtBabyWalk : kYoshiArtBabyStand, a);
    } else if (l.y >= foot - 17 && l.y < foot - 17 + kEggRows) {
      int row = l.y - (foot - 17);
      Art(&l, (int)left - 8 + (row < 8) * Tilt(a), row, kYoshiArtEgg, a);
    }
  }
}
