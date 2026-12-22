// Open-world hotbar HUD (ticket 016). Not part of the ROM-free unit tests: it uses the menu's font and g_ow.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_hud.h"
#include "ow_edit.h"
#include "ow_cam.h"
#include "ow_aim.h"
#include "ow_edit.h"
#include "ow_folk_game.h"
#include "ow_fort_game.h"
#include "ow_fort_draw.h"
#include "ow_craft.h"
#include "ow_clock.h"
#include "ow_hp.h"
#include "ow_inv.h"
#include "ow_input.h"
#include "ow_trade.h"
#include "ow_items.h"
#include "ow_rng.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "smw_rtl.h"
#include "variables.h"

const uint8_t *GameMenuGlyph(unsigned char ch);  // game_menu.c: 5 columns, bit n = row n.

enum { kCell = 14, kIcon = 12, kBarW = 8 * kCell };
// A world canvas (width set) takes positions on the native screen and follows the zoom, clipped to the picture.
typedef struct Canvas { uint8_t *pixels; int pitch, scale, offset, width, zoom_q8; } Canvas;

static Canvas WorldCanvas(uint8_t *pixels, int pitch, int width, int scale) {
  return (Canvas){pixels, pitch, scale, (width - 256) / 2, width, SmwLocalCoopZoomQ8()};
}

// A native position from the middle of the picture to output pixels.
static int Zoomed(const Canvas *c, int from_middle, int size) {
  int64_t d = 224 * 256, n = d + 2 * c->zoom_q8;
  int64_t v = 2 * from_middle * d * c->scale + size * n * c->scale;
  return v < 0 ? 0 : (int)(v / (2 * n));
}

static void Fill(const Canvas *c, int x, int y, int w, int h, uint32_t color) {
  if (c->width) {
    int right = IntMin(Zoomed(c, x + w - 128, c->width), c->width * c->scale);
    int bottom = IntMin(Zoomed(c, y + h - 112, 224), 224 * c->scale);
    x = Zoomed(c, x - 128, c->width), y = Zoomed(c, y - 112, 224);
    w = right - x, h = bottom - y;
  } else {
    x = (x + c->offset) * c->scale, y *= c->scale, w *= c->scale, h *= c->scale;
  }
  for (int row = 0; row < h; row++) {
    uint32_t *out = (uint32_t *)(c->pixels + (y + row) * c->pitch) + x;
    for (int col = 0; col < w; col++)
      out[col] = color;
  }
}

static void Text(const Canvas *c, int x, int y, const char *text, uint32_t color) {
  for (const char *p = text; *p; p++, x += 6) {
    const uint8_t *g = GameMenuGlyph((unsigned char)*p);
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] & (1 << row))
          Fill(c, x + col, y + row, 1, 1, color);
  }
}

static void Number(const Canvas *c, int x, int y, int n, uint32_t color) {
  char text[4];
  snprintf(text, sizeof(text), "%d", n);
  Text(c, x, y, text, color);
}

// Original icons (ticket 029; ticket 036): blocks and other flat items are a square in the
// registry's body/edge colors (air draws nothing); power-up items are simple pictures from
// Fill - no ROM art.
static uint32_t DimColor(uint32_t col);

// Original silver chevron, shared between the icon and the spinning projectile.
static void Boomerang(const Canvas *c, int x, int y, int phase, bool dim) {
  const OwItemDef *item = OwItem(kOwItemBoomerang);
  for (int i = 0; i < 12; i++)
    for (int j = 0; j < 11; j++) {
      int d = j - abs(i - 6);
      if (d < 0 || d > 4)
        continue;
      uint32_t color = d == 0 || d == 4 || !i || i == 11 ? item->edge :
                       i == 3 || i == 8 ? 0xffed9020 : item->body;
      int u = phase & 1 ? 11 - j : i, v = phase & 1 ? i : j;
      Fill(c, x + (phase & 2 ? 11 - u : u), y + (phase & 2 ? 11 - v : v),
           1, 1, dim ? DimColor(color) : color);
    }
}

// Read the stock extended hammer's SP3 tile directly from the live OBJ bank.
static void Hammer(const Canvas *c, int x, int y, int phase) {
  for (int j = 0; j < 16; j++)
    for (int i = 0; i < 16; i++) {
      int tile = 8 + (i >> 3) + (j >> 3) * 16;
      const uint16 *row = &g_ppu->vram[(PPU_objTileAdr2(g_ppu) + tile * 16 + (j & 7)) & 0x7fff];
      int shift = 7 - (i & 7);
      int index = ((row[0] >> shift) & 1) | ((row[0] >> (shift + 7)) & 2) |
                  (((row[8] >> shift) & 1) << 2) | (((row[8] >> (shift + 8)) & 1) << 3);
      if (!index)
        continue;
      uint32_t rgb = g_ppu->cgram[0xb0 + index];
      int u = phase & 1 ? 15 - j : i, v = phase & 1 ? i : j;
      Fill(c, x + (phase & 2 ? 15 - u : u), y + (phase & 2 ? 15 - v : v), 1, 1,
           0xff000000 | ((rgb & 31) << 19) | ((rgb & 992) << 6) | ((rgb & 31744) >> 7));
    }
}

// Original 12x12 bomb icon. The fuse and highlights blink faster near detonation.
static void BombArt(const Canvas *c, int x, int y, bool flash, bool dim) {
  static const char art[][13] = {
    "........ss.s", "......ff.ss.", ".....f..s.s.", "...#####....",
    "..#+++++#...", ".#+**++++#..", "#+*+++++++#.", "#+++++++++#.",
    "#+++++++++#.", ".#+++++++#..", "..#+++++#...", "...#####....",
  };
  for (int j = 0; j < 12; j++)
    for (int i = 0; i < 12; i++) {
      char v = art[j][i];
      if (v == '.') continue;
      uint32_t color = v == '#' ? OwItem(kOwItemBomb)->edge : v == '*' ? 0xffffffff :
          v == 's' ? 0xffffce30 : v == 'f' ? 0xffb26424 : flash ? 0xffff4832 : OwItem(kOwItemBomb)->body;
      Fill(c, x + i, y + j, 1, 1, dim ? DimColor(color) : color);
    }
}

static uint32_t Argb(uint16_t c) { return 0xff000000 | (c & 31) << 19 | (c & 992) << 6 | (c & 31744) >> 7; }

static void CapArt(const Canvas *c, int x, int y, bool dim) {
  uint32_t stalk = 0xffb0a0a8;
  Fill(c, x + 4, y + 8, 4, 4, dim ? DimColor(stalk) : stalk);
  for (int j = 0; j < 8; j++)
    for (int i = 0; i < 12; i++) {
      uint16_t v = OwCapPixel(i < 6 ? i * 3 : 31 - (11 - i) * 3, j * 2, true, 0);
      if (v) Fill(c, x + i, y + j, 1, 1, dim ? DimColor(Argb(v)) : Argb(v));
    }
}

// Ticket 084d. A cap blinks in its last second and a half.
static void DrawCaps(const Canvas *c) {
  for (int p = 0; p < 4; p++) {
    const OwCap *cap = &g_ow.caps[p];
    uint32_t left = cap->until - g_ow.clock;
    if (!OwWorldOn() || cap->until <= g_ow.clock || (left < 90 && left & 8) || abs(cap->x - g_ow.window_x0) > 1024) continue;
    int x = (cap->x - g_ow.window_x0) * 16 - 8 - (int16)mirror_current_layer1_xpos;
    int y = (cap->y - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    for (int j = 0; j < 16; j++)
      for (int i = 0; i < 32; i++) {
        uint16_t v = OwCapPixel(i, j, true, 0);
        if (v) Fill(c, x + i, y + j, 1, 1, Argb(v));
      }
  }
}

static void DrawBombs(const Canvas *c) {
  for (int p = 0; p < (g_simultaneous_coop ? OwZoneSlots() : 1); p++)
    for (int i = 0; i < kBombSlots; i++) {
      const OwBomb *b = &g_ow.bombs[p].lit[i];
      if (b->fuse <= 1) continue;
      int x = (b->x - g_ow.window_x0) * 16 + 2 - (int16)mirror_current_layer1_xpos;
      int y = (b->y - g_ow.window_y0) * 16 + 2 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
      BombArt(c, x, y, (b->fuse / (b->fuse > 60 ? 12 : 4)) & 1, false);
    }
}

// Ticket 086a: a Sumo Bro's lightning and flames. Their stock tiles are not among those the world keeps loaded.
static void DrawSumoFire(const Canvas *c) {
  static const char *const bolt[] = {"....#####.", "...#+++#..", "..#+*+#...", ".#+*+###..", "#+**+++#..", "####+*+#..",
                                     "...#*+#...", "..#*+#....", ".#*+#.....", ".#+#......", "#+#.......", "##........"};
  int left = (int16)mirror_current_layer1_xpos, top = (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  for (int k = 0; k < 12; k++) {
    if (spr_current_status[k] < 8 || spr_spriteid[k] != 0x2b || spr_decrementing_table1540[k])
      continue;
    int x = (int16)PAIR16(spr_xpos_hi[k], spr_xpos_lo[k]) - left, y = (int16)PAIR16(spr_ypos_hi[k], spr_ypos_lo[k]) - top;
    for (int j = 0; j < 12; j++)
      for (int i = 0; i < 10; i++)
        if (bolt[j][i] != '.')
          Fill(c, x + 3 + (g_ow.clock & 4 ? 9 - i : i), y + 2 + j, 1, 1, bolt[j][i] == '#' ? 0xffb05000 : bolt[j][i] == '+' ? 0xffffd020 : 0xffffffe0);
  }
  for (int k = 0; k < 10; k++) {
    int left_over = cluster_spr_table0f4a[k];
    if (cluster_spr_spriteid[k] != 6 || !left_over)
      continue;
    int x = (int16)PAIR16(cluster_spr_xpos_hi[k], cluster_spr_xpos_lo[k]) - left;
    int foot = (int16)PAIR16(cluster_spr_ypos_hi[k], cluster_spr_ypos_lo[k]) - top + 32;
    int tall = IntMin(IntMin(left_over / 2, 64 - left_over / 2) + 6, 30);  // Grows, burns and dies down.
    for (int j = 0; j < tall; j++)
      for (int i = 0; i < 16; i++) {
        int sway = (OwHash3(90, j >> 2, g_ow.clock / 4 + k) & 3) * j / tall;
        int half = (tall - j) * 8 / tall + (j < 5 ? 0 : 1), d = abs(i - 8 - sway + 1);
        if (d <= half)
          Fill(c, x + i, foot - 1 - j, 1, 1, d * 3 < half && j < tall / 2 ? 0xfffff8c0 : d * 3 < half * 2 ? 0xffffc020 : d < half ? 0xfff07010 : 0xffa82008);
      }
  }
}

// Ticket 082: the stronghold key floats over whoever carries it. It is not an item, so no slot shows it.
static void DrawFortKey(const Canvas *c, int p) {
  static const char art[][13] = {".####.......", "#++++#######", "#+..+++++++#", "#++++#+#+###", ".####.#.#..."};
  if (!g_ow.forts.key[OwZonePlayer(p)]) return;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) - (int16)mirror_current_layer1_xpos + 2;
  int y = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) - (int16)mirror_current_layer1_ypos + (g_ow.clock / 16 & 1);
  if (!*SmwPlayerCtxByte(p, &player_current_power_up)) y += 8;
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 12; i++)
      if (art[j][i] != '.')
        Fill(c, x + i, y - 4 + j, 1, 1, art[j][i] == '#' ? 0xff5a3000 : 0xffffd020);
}

static void DrawThrows(const Canvas *c, int p) {
  const OwThrows *t = &g_ow.throws[p];
  for (int i = 0; i < 2; i++) {
    const OwFlight *f = i ? &t->boomerang : &t->hammer;
    if (!f->dir)
      continue;
    int x = (int32_t)(f->x - (uint32_t)g_ow.window_x0 * 16) - (int16)mirror_current_layer1_xpos;
    int y = f->y - g_ow.window_y0 * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    int phase = (g_ow.clock / 4) & 3;
    if (i)
      Boomerang(c, x - 6, y - 6, phase, false);
    else
      Hammer(c, x - 8, y - 8, phase);
  }
}

// Original pixel art shared by the hotbar, crafting page and held tools.
// The head moves from above the hand to below it, mirrored for left-facing players.
static void ToolArt(const Canvas *c, const OwItemDef *item, int x, int y, int dir, int dx, int dy, bool dim) {
  static const char heads[][8][9] = {
    [kDigPick]   = {"####....", ".#++#...", "..#*+#..", "...#++#.", "....#+#.", ".....#+#", "......##", ".......#"},
    [kDigShovel] = {"....####", "..##**+#", ".#++*++#", ".#+++++#", "..#+++#.", "...#++#.", "....##..", "........"},
    [kDigAxe]    = {"...##...", "..#++#..", ".#++#.#.", "..#+++#.", "...#+++#", "...#++*#", "..#++*#.", "..####.."},
  };
  uint32_t colors[] = {0xff482718, 0xffdc9144, item->edge, item->body, 0xfffffadc};
  if (dim)
    for (int i = 0; i < 5; i++)
      colors[i] = DimColor(colors[i]);
  if (item == OwItem(kOwItemBomb)) {
    BombArt(c, x - 1, y - 10, false, dim);
    return;
  }
  if (item == OwItem(kOwItemBounceCap)) {
    CapArt(c, x - 1, y - 10, dim);
    return;
  }
  if (item == OwItem(kOwItemBoomerang)) {
    Boomerang(c, x - 1, y - 10, 0, dim);
    return;
  }
  if (item == OwItem(kOwItemHammer)) {
    Fill(c, x + 3, y - 7, 3, 9, colors[0]);
    Fill(c, x + 4, y - 6, 1, 7, colors[1]);
    Fill(c, x, y - 10, 10, 6, colors[2]);
    Fill(c, x + 1, y - 9, 8, 4, colors[3]);
    Fill(c, x + 1, y - 9, 7, 1, colors[4]);
    return;
  }
  int steps = IntMax(dx, abs(dy));
  if (item->tool.kind == kToolMelee) {
    // Short grip, brass crossguard and a tapered blade along the swing vector.
    int guard = steps / 3;
    for (int i = 0; i <= steps + 2; i++) {
      int sx = x + dir * (i * dx / steps), sy = y + i * dy / steps;
      int radius = i < guard || i >= steps ? 1 : 2;
      Fill(c, sx - radius, sy - radius, 2 * radius + 1, 2 * radius + 1, colors[i < guard ? 0 : 2]);
    }
    for (int i = guard + 1; i <= steps + 1; i++) {
      int sx = x + dir * (i * dx / steps), sy = y + i * dy / steps;
      if (i < steps)
        Fill(c, sx - 1, sy - 1, 3, 3, colors[3]);
      Fill(c, sx, sy, 1, 1, colors[4]);
    }
    for (int j = -3; j <= 3; j++)
      Fill(c, x + dir * ((guard * dx - j * dy) / steps), y + (guard * dy + j * dx) / steps,
           2, 2, colors[1]);
    return;
  }
  for (int i = 0; i <= steps; i++) {
    int sx = x + dir * (i * dx / steps), sy = y + i * dy / steps;
    Fill(c, sx - 1, sy - 1, 3, 3, colors[0]);
    Fill(c, sx, sy, 2, 1, colors[1]);
  }
  for (int r = 0; r < 8; r++)
    for (int col = 0; col < 8; col++) {
      char ch = heads[item->tool.dig_kind][r][col];
      if (ch != '.')
        Fill(c, x + dir * (dx + col - 3), y + dy + r - 4, 1, 1,
             colors[ch == '#' ? 2 : ch == '+' ? 3 : 4]);
    }
}

// Temporary original inventory marks. Share silhouettes across tiers.
static bool ItemMark(const Canvas *c, int x, int y, int id, bool dim) {
  const OwItemDef *d = OwItem(id);
  if (id < 71 && id != 23 && id != 31 && (id < 52 || id > 57)) return false;
  uint32_t body = dim ? DimColor(d->body) : d->body;
  uint32_t edge = dim ? DimColor(d->edge) : d->edge;
  if (d->kind == kKindHelm) {
    Fill(c, x + 1, y + 3, 10, 8, edge);
    Fill(c, x + 2, y + 2, 8, 4, body);
    Fill(c, x + 2, y + 6, 2, 4, body);
    Fill(c, x + 8, y + 6, 2, 4, body);
  } else if (d->kind == kKindVest) {
    Fill(c, x + 2, y + 2, 8, 9, edge);
    Fill(c, x + 3, y + 4, 6, 6, body);
    Fill(c, x, y + 1, 4, 4, body);
    Fill(c, x + 8, y + 1, 4, 4, body);
  } else {
    Fill(c, x, y + 1, 12, 10, edge);
    Fill(c, x + 1, y + 2, 10, 8, body);
    Text(c, x + 4, y + 3, (char[]){d->name[0], 0}, edge);
  }
  return true;
}

static void Icon(const Canvas *c, int x, int y, int item) {
  switch (item) {
    case kOwItemMushroom:  // Red cap over a white stalk.
      Fill(c, x + 1, y, kIcon - 2, 6, 0xffd82800);
      Fill(c, x + 3, y + 6, 6, kIcon - 6, 0xffffffff);
      return;
    case kOwItemCape:  // Yellow, wide at the bottom.
      Fill(c, x + 4, y, 4, 3, 0xffffd800);
      Fill(c, x + 2, y + 3, 8, 4, 0xffffd800);
      Fill(c, x, y + 7, kIcon, 5, 0xffffd800);
      return;
    case kOwItemFlower:  // Orange bloom on a green stalk.
      Fill(c, x + 2, y, 8, 6, 0xffff8c00);
      Fill(c, x + 5, y + 6, 2, kIcon - 6, 0xff5fb83c);
      return;
    default:
      break;
  }
  const OwItemDef *def = OwItem(item);
  if (def->kind == kKindTool) {
    ToolArt(c, def, x + 1, y + 10, 1, 6, -6, false);
    return;
  }
  if (def->kind == kKindNone || ItemMark(c, x, y, item, false))
    return;
  Fill(c, x, y, kIcon, kIcon, def->edge);
  Fill(c, x + 1, y + 1, kIcon - 2, kIcon - 2, def->body);
  if (item == kOwGrass)
    Fill(c, x + 1, y + 6, kIcon - 2, kIcon - 7, OwItem(kOwDirt)->body);  // Grass on a dirt body.
}

// Ticket 028: HP hearts above the hotbar. Original pixel art from rectangles: a 7x6 heart,
// 2 HP per heart (kOwMaxHp / 2 = 10 hearts): full red, half = left half red, empty dark.
enum { kHeartW = 7, kHeartH = 6, kHeartGap = 4 };
static const uint32_t kHeartFull = 0xffd82800, kHeartEmpty = 0xff404048;

static void Heart(const Canvas *c, int x, int y, uint32_t color) {
  Fill(c, x + 1, y, 2, 1, color);
  Fill(c, x + 4, y, 2, 1, color);
  Fill(c, x, y + 1, kHeartW, 2, color);
  Fill(c, x + 1, y + 3, 5, 1, color);
  Fill(c, x + 2, y + 4, 3, 1, color);
  Fill(c, x + 3, y + 5, 1, 1, color);
}

// The dark heart with its left half red (columns 0-3 of the shape).
static void HeartHalf(const Canvas *c, int x, int y) {
  Heart(c, x, y, kHeartEmpty);
  Fill(c, x + 1, y, 2, 1, kHeartFull);
  Fill(c, x, y + 1, 4, 2, kHeartFull);
  Fill(c, x + 1, y + 3, 3, 1, kHeartFull);
  Fill(c, x + 2, y + 4, 2, 1, kHeartFull);
  Fill(c, x + 3, y + 5, 1, 1, kHeartFull);
}

// Ticket 049: the day/night icon left of the hearts - original pixel art from Fill, like the
// icons above. Sun by day (phase 0..59%), pale crescent moon by night (phase 60..99%).
enum { kDayIcon = 8 };
static void DayIcon(const Canvas *c, int x, int y) {
  if (OwIsNight(g_ow.clock)) {
    const uint32_t col = 0xffdcdcf0;  // Pale moon: a crescent open to the right.
    Fill(c, x + 3, y, 4, 1, col);
    Fill(c, x + 2, y + 1, 2, 1, col);
    Fill(c, x + 1, y + 2, 2, 4, col);
    Fill(c, x + 2, y + 6, 2, 1, col);
    Fill(c, x + 3, y + 7, 4, 1, col);
    return;
  }
  const uint32_t col = 0xffffd800;  // Sun: a yellow core with rays.
  Fill(c, x + 2, y + 2, 4, 4, col);
  Fill(c, x + 3, y, 2, 1, col), Fill(c, x + 3, y + 7, 2, 1, col);
  Fill(c, x, y + 3, 1, 2, col), Fill(c, x + 7, y + 3, 1, 2, col);
  Fill(c, x + 1, y + 1, 1, 1, col), Fill(c, x + 6, y + 1, 1, 1, col);
  Fill(c, x + 1, y + 6, 1, 1, col), Fill(c, x + 6, y + 6, 1, 1, col);
}

// Ticket 136: the day counter beside the sun/moon icon: "D" plus the day number
// (g_ow.clock / kOwDayFrames + 1, so day 1 at the start), drawn with the coin count's small
// digits and dark plate, above the icon - the heart row starts 2 px right of the icon and the
// coin plate sits below it, so above is the only spot that overlaps nothing. Up to 4 digits;
// 9999 beyond. Read-only, like the rest of this file.
static void DayCount(const Canvas *c, int x, int y) {
  uint32_t day = g_ow.clock / kOwDayFrames + 1;
  if (day > 9999)
    day = 9999;
  char text[8];
  int len = snprintf(text, sizeof(text), "D%u", (unsigned)day);
  Fill(c, x - 1, y - 1, 2 + 6 * len, 9, 0xff10141c);
  Text(c, x, y, text, 0xffffffff);
}

// kOwMaxHp/2 hearts for hp points, left to right, centred inside the kBarW-wide bar at (x, y).
static void Hearts(const Canvas *c, int x, int y, int hp) {
  if (hp < 0)
    hp = 0;
  if (hp > kOwMaxHp)
    hp = kOwMaxHp;
  int x0 = x + (kBarW - (kOwMaxHp / 2 * (kHeartW + kHeartGap) - kHeartGap)) / 2;
  for (int k = 0; k < kOwMaxHp / 2; k++) {
    int hx = x0 + k * (kHeartW + kHeartGap);
    if (hp >= 2 * k + 2)
      Heart(c, hx, y, kHeartFull);
    else if (hp == 2 * k + 1)
      HeartHalf(c, hx, y);
    else
      Heart(c, hx, y, kHeartEmpty);
  }
}

static void CoinIcon(const Canvas *c, int x, int y) {
  Fill(c, x + 1, y, 4, 8, 0xffdb8400);
  Fill(c, x, y + 1, 6, 6, 0xffffce31);
  Fill(c, x + 1, y + 2, 1, 4, 0xfffff2a0);
  Fill(c, x + 3, y + 2, 1, 4, 0xffbc6300);
}

static void Coins(const Canvas *c, int x, int y, uint32_t balance) {
  char text[11];
  int digits = snprintf(text, sizeof(text), "%u", (unsigned)balance);
  Fill(c, x - 2, y - 2, 13 + 6 * digits, 12, 0xff10141c);
  CoinIcon(c, x, y);
  Text(c, x + 10, y, text, 0xffffffff);
}

static const char *const kNpcNames[32] = {
    "PIP",    "MOSS",   "TANSY",  "BRAM",   "OLIVE",  "RUFUS",  "FERN",   "SAGE",
    "DAISY",  "CLOVER", "ROBIN",  "WREN",   "HAZEL",  "MAPLE",  "BIRCH",  "CEDAR",
    "POPPY",  "LUPIN",  "ASTER",  "IRIS",   "BASIL",  "THYME",  "SPROUT", "NETTLE",
    "ROSE",   "LILY",   "VINE",   "OAK",    "ELM",    "ASH",    "WILLOW", "BRIAR",
};

static void DialogueBox(const Canvas *c, int player, int y) {
  const OwTown *town = &g_ow.town;
  const OwNpc *npc = OwTownFind(town, g_ow.dialogue.player[player].npc);
  if (!npc) return;
  Fill(c, 21, y, 214, 41, 0xff10141c);
  Fill(c, 22, y + 1, 212, 39, 0xffffd23f);
  Fill(c, 23, y + 2, 210, 37, 0xff1e222c);
  static const char *const levels[kLevels] = {"STRANGER", "ACQUAINTANCE", "FRIEND", "CLOSE FRIEND", "BEST FRIEND"};
  bool hostile = OwHostile(&g_ow.folks, player, town->left);
  const char *level = hostile ? "HOSTILE" : levels[OwFolkLevel(player, npc)];
  Text(c, 54, y + 6, kNpcNames[npc->who % 32], 0xffffd23f);
  Text(c, 229 - 6 * (int)strlen(level), y + 6, level, hostile ? 0xffff8080 : 0xffa8d8f0);
  OwPersona who = OwFolkPersona(npc);
  int lost = OwFolkFriend(g_ow.seed, town->left, npc->home, town->count);
  char place[24], text[96];
  OwVillageName(g_ow.seed, town->left, place);
  int line = g_ow.dialogue.player[player].line, fort = IntMax(OwFortNext(), 0);
  const OwFortSite *site = OwFortSiteAt(g_ow.seed, fort);
  int way = site->stump - (town->left + npc->x / 16);
  OwTalkFill(text, sizeof(text), OwTalkText(line), &(OwTalkWords){
    place, kNpcNames[town->actors[lost < 0 ? 0 : lost].who % 32], OwItem(who.likes)->name, OwItem(who.dislikes)->name,
    line == kOwFortLine ? IntMax((abs(way) + 25) / 50 * 50, 50)
                        : OwFine(&g_ow.folks, player, town->left, __builtin_popcount(g_ow.story.keys[player])),
    OwFortName(OwFortDefAt(fort)->number), way < 0 ? "left" : "right",
    site->y < site->ground ? "in the sky" : site->top < 230 ? "near the top" : site->top < 340 ? "halfway down" : "very deep"});
  char label[] = "P1";
  label[1] += player;
  Text(c, 29, y + 6, label, 0xffffd23f);
  Text(c, 29, y + 28, "A/B", 0xffa8d8f0);
  int x = 54;
  y += 11;
  for (const char *s = text; *s; s++) {
    if (*s == '\n') {
      x = 54;
      y += 11;
    } else {
      char glyph[] = {*s, 0};
      Text(c, x, y + 6, glyph, 0xffffffff);
      x += 6;
    }
  }
}

// A slot's icon with its count at the bottom right, drawn at (x, y) inside a kCell square.
static void Stack(const Canvas *c, int x, int y, int item, int count) {
  Icon(c, x + 1, y + 1, item);
  if (!item)
    return;
  int nx = x + 1 + kIcon - 6 * (count > 9 ? 2 : 1) + 1;
  Number(c, nx + 1, y + kCell - 7, count, 0xff000000);
  Number(c, nx, y + kCell - 8, count, 0xffffffff);
}

// First row on screen of a list whose cursor stays in view.
static int ListStart(int cursor, int rows) { return cursor >= rows ? cursor - rows + 1 : 0; }

enum { kInvX = (256 - kBarW) / 2, kInvY = 40, kGearW = 38, kGearX = (256 - kOwGearCells * kGearW) / 2 };
static void InvCell(int i, int *x, int *y) {  // Slot i of the inventory screen; from kOwSlots the worn things.
  *x = i >= kOwSlots ? kGearX + (i - kOwSlots) * kGearW : kInvX + i % 8 * kCell;
  *y = kInvY + i / 8 * kCell + (i >= kOwSlots ? 6 : i >= 8 ? 3 : 0);  // A gap under the hotbar row.
}

enum { kCraftW = 236, kCraftX = (256 - kCraftW) / 2, kCraftY = 28, kCraftRows = 8 };
static int CraftList(const OwInv *v, uint8_t *list, int *cursor) {  // The recipes shown, and the cursor's place in them.
  int n = 0;
  *cursor = 0;
  for (int i = 0; i < kOwRecipeCount; i++) {
    if (!OwRecipeVisible(kOwRecipes[i].out)) continue;
    if (i == v->rcursor) *cursor = n;
    list[n++] = i;
  }
  return n;
}
static int CraftStart(int n, int cursor) {  // 8 visible rows around the cursor, clamped to the list.
  return IntMax(0, IntMin(cursor - 3, n - kCraftRows));
}

// The two pages are tabs, as on the pause menu.
enum { kTabY = 8, kTabH = 14, kTabW = 96, kTabX = 128 - kTabW };
static void Tabs(const Canvas *c, int page) {
  static const char *const names[] = {"INVENTORY", "CRAFTING"};
  for (int i = 0; i < 2; i++) {
    Fill(c, kTabX + i * kTabW + 1, kTabY + 2, kTabW - 2, kTabH - 2, i == page ? 0xffffd23f : 0xff3a4150);
    Text(c, kTabX + i * kTabW + (kTabW - 6 * (int)strlen(names[i])) / 2, kTabY + 5, names[i], i == page ? 0xff10141c : 0xffffffff);
  }
  bool pad = OwInputOnPad();
  Text(c, kTabX - 20, kTabY + 5, pad ? "LB" : "TAB", 0xffa8d8f0);
  if (pad) Text(c, kTabX + 2 * kTabW + 8, kTabY + 5, "RB", 0xffa8d8f0);
}

static void ChestBox(const Canvas *c, int player, int slot, int y, int rows) {
  const OwChestMenu *m = &g_ow.chests.menu[player];
  const OwChest *box = &g_ow.chests.table.entries[m->index - 1];
  const OwInv *v = &g_ow.inv[slot];
  Fill(c, 9, y, 238, 28 + rows * 16, 0xff10141c);
  char title[] = "P1  CHEST";
  title[1] += player;
  Text(c, 14, y + 3, title, 0xffffd23f);
  Text(c, 131, y + 3, "INVENTORY", 0xffffffff);
  for (int side = 0; side < 2; side++) {
    int x = 14 + side * 117;
    int first = side == m->side ? ListStart(m->row, rows) : 0;
    for (int i = first; i < first + rows; i++) {
      int sy = y + 14 + (i - first) * 16;
      int id = side ? v->item[i] : box->item[i];
      int n = side ? v->count[i] : box->count[i];
      Fill(c, x, sy, 111, kCell, side == m->side && i == m->row ? 0xffffd23f : 0xff3a4150);
      Fill(c, x + 1, sy + 1, 109, kCell - 2, 0xff1e222c);
      if (!id) continue;
      if (id == kChestCoins) CoinIcon(c, x + 5, sy + 4);
      else Icon(c, x + 2, sy + 1, id);
      Text(c, x + 17, sy + 4, id == kChestCoins ? "COINS" : OwItem(id)->name, 0xffffffff);
      char amount[8];
      snprintf(amount, sizeof(amount), "%d", n);
      Text(c, x + 94, sy + 4, amount, 0xffffd23f);
    }
  }
  int footer = y + 16 + rows * 16;
  char action[32];
  snprintf(action, sizeof(action), "A %s   %d/%d", m->side ? "STORE" : "TAKE", m->row + 1, m->side ? kOwSlots : kChestSlots);
  Text(c, 14, footer, action, 0xffa8d8f0);
  Text(c, 195, footer, "B CLOSE", 0xffa8d8f0);
}

static void TradeBox(const Canvas *c, int player, int p, int y, int rows) {
  const OwTalk *talk = &g_ow.dialogue.player[player];
  const OwInv *v = &g_ow.inv[p];
  char label[] = "P1";
  label[1] += player;
  Fill(c, 9, y, 238, 28 + rows * 16, 0xff10141c);
  Text(c, 14, y + 3, label, 0xffffd23f);
  if (OwRaidClosed(&g_ow.raids, g_ow.town.left, g_ow.clock)) {
    Text(c, 34, y + 3, "CLOSED   B CLOSE", 0xffffd23f);
    return;
  }
  Coins(c, 170, y + 3, g_ow.coins[p]);
  if (talk->line == kOwUpgrade) {
    OwUpgrade list[kOwSlots];
    int n = OwUpgrades(v, list);
    int cursor = OwListMove(talk->cursor, 0, n);
    int start = ListStart(cursor, rows);
    Text(c, 34, y + 3, "UPGRADE", 0xffffffff);
    if (n) {
      char slot[16];
      snprintf(slot, sizeof(slot), "SLOT %d", list[cursor].slot + 1);
      Text(c, 95, y + 3, slot, 0xffa8d8f0);
    } else {
      Text(c, 14, y + 18, "NO TOOLS TO UPGRADE", 0xffa8d8f0);
    }
    for (int i = start; i < n && i < start + rows; i++) {
      OwUpgrade u = list[i];
      int sy = y + 14 + (i - start) * 16;
      Fill(c, 14, sy, 228, kCell, i == cursor ? 0xffffd23f : 0xff3a4150);
      Fill(c, 15, sy + 1, 226, kCell - 2, 0xff1e222c);
      Icon(c, 16, sy + 1, v->item[u.slot]);
      Text(c, 31, sy + 4, OwItem(v->item[u.slot])->name, 0xffffffff);
      char cost[32];
      snprintf(cost, sizeof(cost), "%d %sS %d COINS", kOwUpgradeBars, OwItem(u.bar)->name, u.price);
      Text(c, 106, sy + 4, cost, 0xffffd23f);
    }
    const char *reason = n ? OwUpgradeRefusal(v, g_ow.coins[p], list[cursor]) : NULL;
    int footer = y + 16 + rows * 16;
    if (reason) Text(c, 14, footer, reason, 0xffff8080);
    else if (n) Text(c, 14, footer, "A CONFIRM", 0xffa8d8f0);
    Text(c, 195, footer, "B CLOSE", 0xffa8d8f0);
    return;
  }
  OwOffers o = OwTradeOffers(g_ow.seed, talk->npc, v, g_ow.story.beaten);
  OwMarket market = {&g_ow.dialogue, g_ow.clock / kOwDayFrames, g_ow.town.left, player, g_ow.story.beaten};
  int purse = OwPurseLeft(market, talk->npc);
  Number(c, 167, y + 3, purse, 0xffffd23f);
  const OwNpc *npc = OwTownFind(&g_ow.town, talk->npc);
  int off = npc ? OwLevelDiscount(OwFolkLevel(player, npc)) : 0;
  Text(c, 34, y + 3, "BUY", 0xffffffff);
  Text(c, 131, y + 3, "SELL", 0xffffffff);
  for (int sell = 0; sell <= 1; sell++) {
    int x = sell ? 131 : 14, n = sell ? o.sells : o.buys;
    int cursor = talk->line == (sell ? kOwSell : kOwBuy) ? talk->cursor : -1;
    int start = ListStart(cursor, rows);
    if (!n)
      Text(c, x + 3, y + 18, "EMPTY", cursor >= 0 ? 0xffffd23f : 0xffa8d8f0);
    for (int i = start; i < n && i < start + rows; i++) {
      int sy = y + 14 + (i - start) * 16;
      int item = sell ? v->item[o.slots[i]] : o.stock[i];
      int price = OwPrice(item, sell, off);
      Fill(c, x, sy, 111, kCell, i == cursor ? 0xffffd23f : 0xff3a4150);
      Fill(c, x + 1, sy + 1, 109, kCell - 2, 0xff1e222c);
      if (sell)
        Stack(c, x + 1, sy, item, v->count[o.slots[i]]);
      else
        Icon(c, x + 2, sy + 1, item);
      Text(c, x + 17, sy + 4, OwItem(item)->name, 0xffffffff);
      Number(c, x + 108 - 6 * (price >= 100 ? 3 : price >= 10 ? 2 : 1), sy + 4, price,
             (sell ? price > purse : g_ow.coins[p] < (uint32_t)price) ? 0xffff8080 : 0xffffd23f);
    }
  }
  Text(c, 14, y + 16 + rows * 16, "A CONFIRM   B CLOSE", 0xffa8d8f0);
  if (o.sells > rows) {
    char pos[12];
    snprintf(pos, sizeof(pos), "%d/%d", talk->line == kOwSell ? talk->cursor + 1 : 1, o.sells);
    Text(c, 201, y + 16 + rows * 16, pos, 0xffa8d8f0);
  }
}

// The boxes of the players who talk, trade or have a chest open, from the top down: the top of slot `slot`'s box and the
// rows each list shows. -1: no box.
static int BoxTop(int first, int count, int slot, int *rows) {
  int top = 6, found = -1, trades = 0, lines = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = first; i < first + count && i < 4; i++) {
      int player = OwZonePlayer(i);
      if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
      int line = g_ow.dialogue.player[player].line;
      bool list = g_ow.chests.menu[player].index || OwShopOpen(line);
      if (!pass) {
        trades += list;
        lines += !list && line;
      } else if (list || line) {
        if (i == slot) found = top;
        top += list ? 30 + *rows * 16 : 43;
      }
    }
    // Share the screen vertically when multiple local players are talking.
    *rows = trades ? IntMin(((200 - 43 * lines) / trades - 30) / 16, kOwStockMax) : 0;
  }
  return found;
}

// What the last frame showed, for the pointer.
static int g_hud_width = 256, g_hud_first, g_hud_count = 1;
int OwHudWidth(void) { return g_hud_width; }

static int Row(int x, int y, int x0, int w, int y0, int start, int rows, int n) {  // Rows of 14 px, 2 px apart.
  if (x < x0 || x >= x0 + w || y < y0 || (y - y0) % 16 >= kCell || (y - y0) / 16 >= rows)
    return -1;
  int i = start + (y - y0) / 16;
  return i < n ? i : -1;
}

int OwHudCell(int x, int y) {
  int slot = -1, rows, i;
  for (int s = g_hud_first; s < g_hud_first + g_hud_count && s < 4 && slot < 0; s++)
    if (!g_ow_zones || OwZonePlayer(s) == OwZoneLocalPlayer())
      slot = s;
  if (slot < 0)
    return 0;
  int player = OwZonePlayer(slot), top = BoxTop(g_hud_first, g_hud_count, slot, &rows);
  const OwInv *v = &g_ow.inv[slot];
  const OwTalk *talk = &g_ow.dialogue.player[player];
  const OwChestMenu *m = &g_ow.chests.menu[player];
  if (m->index || OwShopOpen(talk->line)) {
    int y0 = top + 14;
    if (!m->index && talk->line == kOwUpgrade) {
      OwUpgrade list[kOwSlots];
      int n = OwUpgrades(v, list);
      return Row(x, y, 14, 228, y0, ListStart(OwListMove(talk->cursor, 0, n), rows), rows, n) + 1;
    }
    OwOffers o = {0};
    if (!m->index)
      o = OwTradeOffers(g_ow.seed, talk->npc, v, g_ow.story.beaten);
    int left = m->index ? kChestSlots : kOwStockMax;  // Numbers of the right-hand list go on after this.
    for (int side = 0; side < 2; side++) {
      bool here = m->index ? side == m->side : side == (talk->line == kOwSell);
      int start = here ? ListStart(m->index ? m->row : talk->cursor, rows) : 0;
      int n = m->index ? (side ? kOwSlots : kChestSlots) : side ? o.sells : o.buys;
      if ((i = Row(x, y, 14 + side * 117, 111, y0, start, rows, n)) >= 0)
        return i + 1 + side * left;
    }
    return 0;
  }
  if (!v->open)
    return 0;
  if (y >= kTabY && y < kTabY + kTabH && x >= kTabX && x < kTabX + 2 * kTabW)
    return kOwCellTab + (x - kTabX) / kTabW;
  if (v->page) {
    uint8_t list[256];
    int cursor, n = CraftList(v, list, &cursor), row = Row(x, y, kCraftX, kCraftW, kCraftY, CraftStart(n, cursor), kCraftRows, n);
    return row < 0 ? 0 : list[row] + 1;
  }
  for (i = 0; i < kOwSlots + kOwGearCells; i++) {  // The worn things come last.
    int sx, sy;
    InvCell(i, &sx, &sy);
    if (x >= sx && x < sx + kCell && y >= sy && y < sy + kCell)
      return i + 1;
  }
  return 0;
}

static void Centered(const Canvas *c, int middle, int y, const char *text, uint32_t color) {
  int x = middle - (int)strlen(text) * 3;
  Text(c, x + 1, y + 1, text, 0xff10141c);
  Text(c, x, y, text, color);
}

// One or two rows of text on a dark plate at the top, in nobody's way.
static void Banner(const Canvas *c, int y, const char *text, uint32_t color) {
  char row[2][40] = {"", ""};
  sscanf(text, "%39[^\n]\n%39[^\n]", row[0], row[1]);
  int w = 6 * IntMax((int)strlen(row[0]), (int)strlen(row[1])) + 5;
  Fill(c, 128 - w / 2, y, w, row[1][0] ? 24 : 13, 0xff10141c);
  for (int i = 0; i < 2; i++) Centered(c, 128, y + 3 + 11 * i, row[i], color);
}

// Ticket 084: the countdown at the gate, the name when the fight starts, and the HP bar with a mark at each phase.
static void BossHud(const Canvas *c, const OwBoss *b) {
  if (!b || b->state == kBossWipe) return;
  const char *name = kOwBossDefs[b->kind].name;
  Canvas big = {c->pixels, c->pitch, c->scale * 2, c->offset / 2};
  if (b->state == kBossCountdown) {
    char text[4];
    snprintf(text, sizeof(text), "%d", (kBossCountdownFrames - b->timer + 59) / 60);
    Fill(c, 74, 34, 108, 32, 0xff10141c);
    Centered(c, 128, 38, "GATE CLOSES IN", 0xffffffff);
    Centered(&big, 64, 24, text, 0xffffd23f);
    return;
  }
  if (b->state == kBossIntro && b->timer < kBossNameFrames)
    Centered(&big, 64, 24, name, 0xffffd23f);
  // At the top, not above the hotbar: there it hid Goombas whenever the camera followed a jump.
  enum { kW = 132, kX = 128 - kW / 2, kY = 16 };
  int fill = (b->hp * kW + b->hp_max - 1) / b->hp_max;
  Centered(c, 128, kY - 10, name, 0xffffffff);
  Fill(c, kX - 2, kY - 2, kW + 4, 10, 0xff10141c);
  Fill(c, kX, kY, kW, 6, 0xff4a2430);
  if (fill) Fill(c, kX, kY, fill, 6, b->flash ? 0xffffffff : 0xffe03848);
  if (fill) Fill(c, kX, kY, fill, 1, 0xffff98a0);
  int falls = kOwBossDefs[b->kind].falls;
  for (int i = 1; i < 3 && !falls; i++) Fill(c, kX + kW * i / 3, kY, 1, 6, 0xffffffff);
  for (int i = 0; i < falls; i++) {  // One lamp for each time he must still go over.
    Fill(c, kX + kW + 6 + i * 8, kY - 1, 6, 8, 0xff10141c);
    Fill(c, kX + kW + 7 + i * 8, kY, 4, 6, i < falls - b->phase - (b->state == kBossBeaten) ? 0xffffd23f : 0xff4a2430);
  }
  if (b->state == kBossBeaten || (!b->attacks && (b->state == kBossIntro ? b->timer >= kBossNameFrames : b->state == kBossWalk)))
    Banner(c, 30, b->state == kBossBeaten ? kOwBossDefs[b->kind].after : kOwBossDefs[b->kind].before, 0xffffffff);
}

// Ticket 085. A new key, for everyone wherever they are, once the boss has had his last word; the name of the stronghold
// this player walked into; and what was in the reward chest. The last two are kept here and are only a picture.
static void FortHud(const Canvas *c, int player) {
  static struct { int fort, frames, gift, gift_of; unsigned rewards; } seen[4] = {{-1}, {-1}, {-1}, {-1}};
  const OwStory *s = &g_ow.story;
  const OwFortMan *m = &g_ow.forts.man[player];
  uint32_t since = g_ow.clock + 1 - s->key_clock;
  char text[64];
  if (OwFortName(s->last_key) && since >= 150 && since < 630) {
    snprintf(text, sizeof(text), "%s has fallen!\n%d keys to go.", OwFortName(s->last_key), kOwKeyCount - __builtin_popcount(s->beaten));
    Banner(c, 58, since < 390 ? text : OwFortNews(s->last_key), 0xffffd23f);
  }
  int fort = m->fort && m->room ? m->fort : 0;
  static const char *const gifts[] = {NULL, "Heavy boots: stomps hit twice\nas hard. Down in the air: BAM!",
                                      "Bounce cap: put it down with place,\nland on it, hold jump to go high."};
  for (int n = 1; n < countof(gifts); n++)
    if (s->rewards[player] & ~seen[player].rewards & OwStoryBit(n) && seen[player].fort >= 0) seen[player].gift = 300, seen[player].gift_of = n;
  seen[player].rewards = s->rewards[player];
  if (seen[player].gift && seen[player].gift--) Banner(c, 30, gifts[seen[player].gift_of], 0xffffd23f);
  if (fort != seen[player].fort) seen[player].fort = fort, seen[player].frames = fort ? 180 : 0;
  if (seen[player].frames && seen[player].frames--) Banner(c, 8, OwFortName(OwFortDefAt(fort - 1)->number), 0xffffffff);
}

void OwHudDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2}, world = WorldCanvas(pixels, pitch, width, pixel_scale);
  DrawCaps(&world);
  DrawBombs(&world);
  DrawSumoFire(&world);
  if (count > 4)
    count = 4;
  g_hud_width = width, g_hud_first = first, g_hud_count = count;
  for (int i = 0; i < count && first + i < 4; i++) {
    const OwInv *v = &g_ow.inv[first + i];
    // One bar is centred; two or more form a left/right column pair, filling rows upward.
    int x = count == 1 ? (256 - kBarW) / 2 : i % 2 ? 256 - 8 - kBarW : 8;
    int y = 224 - 4 - kCell - i / 2 * (kCell + 30);
    Fill(&c, x - 2, y - 2, kBarW + 4, kCell + 4, 0xff10141c);
    for (int s = 0; s < kOwHotbar; s++) {
      int sx = x + s * kCell;
      bool sel = s == v->selected;
      Fill(&c, sx, y, kCell, kCell, sel ? 0xffffd23f : 0xff3a4150);
      Fill(&c, sx + 1, y + 1, kCell - 2, kCell - 2, sel ? 0xff4a4220 : 0xff1e222c);
      Icon(&c, sx + 1, y + 1, v->item[s]);
      if (v->item[s]) {
        Number(&c, sx + 1 + (kIcon - 6 * (v->count[s] > 9 ? 2 : 1) + 1) + 1, y + kCell - 8 + 1, v->count[s], 0xff000000);
        Number(&c, sx + 1 + (kIcon - 6 * (v->count[s] > 9 ? 2 : 1) + 1), y + kCell - 8, v->count[s], 0xffffffff);
      }
    }
    // Keep each balance under its own hearts, including shared-screen co-op.
    Coins(&c, x, y - 12, g_ow.coins[first + i]);
    int hy = y - 12 - 2 - kHeartH - 1;
    Hearts(&c, x, hy, g_ow.hp[first + i].hp);
    // Ticket 049: the sun or moon left of the heart row, which is centred in the bar: its
    // first heart sits at x + 3, so the 8 px icon goes at x - 6, one pixel clear of it.
    int ix = x + (kBarW - (kOwMaxHp / 2 * (kHeartW + kHeartGap) - kHeartGap)) / 2 - kDayIcon - 1;
    DayIcon(&c, ix, hy - 1);
    // Ticket 136: the day number above the icon, aligned with its left edge.
    DayCount(&c, ix, hy - 10);
    // Ticket 037: the mining progress bar, above the hearts: 24 x 3, fills as the mine goes on.
    int p = first + i;
    if (g_ow.mine_left[p]) {
      int bx = x + (kBarW - 24) / 2, by = hy - 3 - 2;
      Fill(&c, bx - 1, by - 1, 26, 5, 0xff10141c);
      Fill(&c, bx, by, 24, 3, 0xff3a4150);
      int done = (int)g_ow.mine_total[p] - (int)g_ow.mine_left[p];
      int fill = done * 24 / (g_ow.mine_total[p] ? g_ow.mine_total[p] : 1);
      if (fill > 24)
        fill = 24;
      if (fill > 0)
        Fill(&c, bx, by, fill, 3, 0xffffd23f);
    }
  }
  for (int i = first; i < first + count && i < 4; i++)
    if (!g_ow_zones || OwZonePlayer(i) == OwZoneLocalPlayer()) {
      BossHud(&c, OwBossShown(OwZonePlayer(i)));
      FortHud(&c, OwZonePlayer(i));
      break;
    }
  unsigned phase = g_ow.clock % kOwDayFrames;
  if (phase >= kRaidDusk && phase < kRaidDusk + 180 && g_ow.town.count &&
      OwRaidFind(&g_ow.raids, g_ow.town.left, g_ow.clock / kOwDayFrames + 1)) {
    Fill(&c, 103, 26, 50, 17, 0xffffd23f);
    Fill(&c, 104, 27, 48, 15, 0xff951d23);
    Text(&c, 114, 31, "RAID", 0xffffffff);
    Fill(&c, 139, 31, 2, 5, 0xffffffff);
    Fill(&c, 139, 37, 2, 1, 0xffffffff);
  }
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i), rows, top = BoxTop(first, count, i, &rows);
    if (top < 0) continue;
    if (g_ow.chests.menu[player].index)
      ChestBox(&c, player, i, top, rows);
    else if (OwShopOpen(g_ow.dialogue.player[player].line))
      TradeBox(&c, player, i, top, rows);
    else
      DialogueBox(&c, player, top);
  }
  const char *cam = OwCamText();
  if (cam) {  // SMW_OW_CAMTUNE: the live camera values, with lines showing the up/down thresholds.
    Fill(&c, 0, g_ow_cam.up, 6, 1, 0xff40ff40), Fill(&c, 0, g_ow_cam.down, 6, 1, 0xffff4040);
    Text(&c, 8, 8, cam, 0xffffffff);
  }
}

// Ticket 137: name tags above the heads of the villagers near the local player, "PIP - TRADER"
// on the dark plate, in the overlay pass after the world and before the HUD. Render only: reads
// g_ow.town and the camera, writes pixels; nothing enters the snapshot or the hash.
static const char *const kNpcRoleWords[kNpcRoles] = {"TRADER", "SMITH", "GUIDE", "INNKEEPER"};

// Ticket 160: a feeling over a villager's head. 7x7: fear, anger, love, sorrow.
static void Emote(const Canvas *c, int x, int y, int emote) {
  static const struct { uint32_t color; uint8_t row[7]; } art[] = {
    [kEmoteFear] = {0xffffd23f, {0x1c, 0x1c, 0x1c, 0x08, 0x00, 0x1c, 0x1c}},
    [kEmoteAnger] = {0xffff4040, {0x36, 0x63, 0x41, 0x00, 0x41, 0x63, 0x36}},
    [kEmoteHeart] = {0xffff5878, {0x36, 0x7f, 0x7f, 0x7f, 0x3e, 0x1c, 0x08}},
    [kEmoteSad] = {0xff58a8ff, {0x08, 0x08, 0x1c, 0x3e, 0x3e, 0x3e, 0x1c}},
  };
  for (int pass = 0; pass < 2; pass++)
    for (int j = 0; j < 7; j++)
      for (int i = 0; i < 7; i++)
        if (art[emote].row[j] >> i & 1)
          Fill(c, x + i - !pass, y + j - !pass, pass ? 1 : 3, pass ? 1 : 3, pass ? art[emote].color : 0xff10141c);
}

void OwNpcTagsDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  const OwTown *town = &g_ow.town;
  if (!town->count)
    return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i);
    if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
    // The player's centre and feet in window pixels, as the talk target reads them (ow_mode.c).
    int px = (int16)*(uint16 *)SmwPlayerCtxByte(i, &player_xpos) + 8;
    int py = (int16)*(uint16 *)SmwPlayerCtxByte(i, &player_ypos) + 32;
    for (int k = 0; k < town->count; k++) {
      const OwNpc *a = &town->actors[k];
      if (a->state == kNpcInside || a->state == kNpcGone) continue;
      // The sprite's left and the floor line in window pixels, as SmwDrawTownLine draws them.
      int nx = (town->left - g_ow.window_x0) * 16 + a->x;
      int ny = (town->floor - g_ow.window_y0) * 16;
      bool near = abs(nx + 8 - px) <= 48 && abs(ny - py) <= 32;  // 3 tiles across, 2 down.
      if (!near && !a->emote && a->hp == a->hp_max) continue;
      char tag[24];
      snprintf(tag, sizeof(tag), "%s - %s", kNpcNames[a->who % 32], kNpcRoleWords[a->role % kNpcRoles]);
      const OwFolk *f = OwFolkFind(&g_ow.folks, town->left, k);
      const OwStanding *s = OwStandingFind(&g_ow.folks, town->left);
      bool ouch = f && s && f->wound && g_ow.clock - f->hurt < 150 && g_ow.clock + 1 - s->warned[player] < 150 && !s->debt[player];
      if (ouch) strcpy(tag, "THAT HURT! STOP IT!");
      int tw = 6 * (int)strlen(tag) - 1;
      // The sprite's screen position, then the plate centred over the head, 2 px above it.
      // The text keeps its size at any zoom.
      int bx, by;
      OwScreenToCanvas(width, SmwLocalCoopZoomQ8(), nx - (int16)mirror_current_layer1_xpos + 8,
                       ny - 32 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y), &bx, &by);
      if (a->emote) Emote(&c, bx - 3, by - (near ? 22 : 10), a->emote);
      if (a->hp < a->hp_max && (near || !a->emote)) {
        Fill(&c, bx - 9, by - (near ? 14 : 5), 18, 3, 0xff10141c);
        Fill(&c, bx - 8, by - (near ? 13 : 4), (16 * a->hp + a->hp_max - 1) / a->hp_max, 1, 3 * a->hp > a->hp_max ? 0xff70d060 : 0xffff4040);
      }
      if (!near) continue;
      bx -= (tw + 2) / 2, by -= 11;
      if (bx < -c.offset) bx = -c.offset;
      if (bx + tw + 2 > 256 + c.offset) bx = 256 + c.offset - tw - 2;
      if (by < 0) by = 0;
      Fill(&c, bx, by, tw + 2, 9, 0xff10141c);
      Text(&c, bx + 1, by + 1, tag, ouch ? 0xffff8080 : 0xffffffff);
    }
  }
}

// Ticket 138: the village-name banner. When a local player's column enters a
// village (or a cavern outpost in the deep band), "MOSSDALE" - or "OUTPOST:
// DEEPHOLLOW" - shows at the top of the screen for 180 frames: a dark box with
// light text, centred near the top, like the name tags above. Render only: the
// last-village value and the timer are file statics, so nothing enters g_ow,
// the snapshot or the hash (WORKFLOW rule 7). Each machine draws only its own
// player's banner: the loop skips the other players' slots as OwNpcTagsDraw does.
static struct { int32_t last_left; int frames; } kVillageBanner[4] = {
  { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 },
};

// Ticket 160: a death, a village that turns on this player, a peace. Read from the state, so nothing to keep.
static void VillageNews(const Canvas *c, int player, int tx) {
  const OwTown *town = &g_ow.town;
  if (!town->count || tx < town->left - 40 || tx > town->right + 40) return;
  char place[24], text[48] = "";
  uint32_t color = 0xffffffff;
  OwVillageName(g_ow.seed, town->left, place);
  const OwStanding *s = OwStandingFind(&g_ow.folks, town->left);
  if (s && s->since[player] && g_ow.clock + 1 - s->since[player] < 180) {
    snprintf(text, sizeof(text), s->debt[player] ? "%s TURNS ON YOU!" : "PEACE WITH %s", place);
    color = s->debt[player] ? 0xffff8080 : 0xffa8d8f0;
  }
  for (int i = 0; i < town->count; i++) {
    const OwFolk *f = OwFolkFind(&g_ow.folks, town->left, i);
    if (f && f->died && g_ow.clock + 1 - f->died < 240)
      snprintf(text, sizeof(text), "%s IS GONE.", kNpcNames[town->actors[i].who % 32]), color = 0xffffffff;
  }
  if (!text[0]) return;
  int w = 6 * (int)strlen(text) - 1, x = (256 - w - 2) / 2;
  Fill(c, x, 46, w + 2, 9, 0xff10141c);
  Text(c, x + 1, 47, text, color);
}

void OwVillageBannerDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i);
    if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
    // The player's world tile column and row, as OwInvUiDraw reads them.
    int tx = g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(player, &player_xpos) + 8) / 16;
    int ty = g_ow.window_y0 + (*(uint16 *)SmwPlayerCtxByte(player, &player_ypos) + 16) / 16;
    VillageNews(&c, player, tx);
    OwVillage v = OwVillageAt(g_ow.seed, tx);
    OwVillage o = OwOutpostAt(g_ow.seed, tx);
    // Outposts sit in the deep band (row 192 and below, where the world chunks
    // place them) and villages at the surface (row 152 and above), so depth
    // tells the two apart where one column carries both.
    int32_t left = INT32_MIN;
    bool outpost = false;
    if (ty >= 192 && o.count) {
      left = o.left;
      outpost = true;
    } else if (v.count)
      left = v.left;
    if (left != kVillageBanner[player].last_left) {
      kVillageBanner[player].last_left = left;
      if (left != INT32_MIN)
        kVillageBanner[player].frames = 180;
    }
    if (!kVillageBanner[player].frames || kVillageBanner[player].last_left == INT32_MIN)
      continue;  // The timer ran out, or the player left the village: the banner ends with them.
    kVillageBanner[player].frames--;
    char text[24];
    if (outpost)
      strcpy(text, "OUTPOST: ");
    else
      text[0] = 0;
    OwVillageName(g_ow.seed, kVillageBanner[player].last_left, text + strlen(text));
    int tw = 6 * (int)strlen(text) - 1;  // The tags' measure: 6 px per letter.
    int bx = (256 - tw - 2) / 2, by = 8;  // Centred near the top, clear of the raid banner at row 26.
    Fill(&c, bx, by, tw + 2, 9, 0xff10141c);
    Text(&c, bx + 1, by + 1, text, 0xffffffff);
  }
}

// Ticket 039: the same colors at 40 % brightness, and Icon drawn with them, for crafting
// rows that cannot be made yet (the row is dimmed).
static uint32_t DimColor(uint32_t col) {
  return 0xff000000u | (uint32_t)(((col >> 16) & 0xff) * 40 / 100) << 16 |
         (uint32_t)(((col >> 8) & 0xff) * 40 / 100) << 8 | (uint32_t)((col & 0xff) * 40 / 100);
}

static void IconDim(const Canvas *c, int x, int y, int item) {
  switch (item) {
    case kOwItemMushroom:
      Fill(c, x + 1, y, kIcon - 2, 6, DimColor(0xffd82800));
      Fill(c, x + 3, y + 6, 6, kIcon - 6, DimColor(0xffffffff));
      return;
    case kOwItemCape:
      Fill(c, x + 4, y, 4, 3, DimColor(0xffffd800));
      Fill(c, x + 2, y + 3, 8, 4, DimColor(0xffffd800));
      Fill(c, x, y + 7, kIcon, 5, DimColor(0xffffd800));
      return;
    case kOwItemFlower:
      Fill(c, x + 2, y, 8, 6, DimColor(0xffff8c00));
      Fill(c, x + 5, y + 6, 2, kIcon - 6, DimColor(0xff5fb83c));
      return;
    default:
      break;
  }
  const OwItemDef *def = OwItem(item);
  if (def->kind == kKindTool) {
    ToolArt(c, def, x + 1, y + 10, 1, 6, -6, true);
    return;
  }
  if (def->kind == kKindNone || ItemMark(c, x, y, item, true))
    return;
  Fill(c, x, y, kIcon, kIcon, DimColor(def->edge));
  Fill(c, x + 1, y + 1, kIcon - 2, kIcon - 2, DimColor(def->body));
  if (item == kOwGrass)
    Fill(c, x + 1, y + 6, kIcon - 2, kIcon - 7, DimColor(OwItem(kOwDirt)->body));
}

// Inventory screen (tickets 017, 030) of player p, with its two pages (ticket 039): Inventory
// is 4 rows x 8, hotbar on top, cursor, held stack, info strip below, and the equip cell under
// the grid. Crafting lists the recipes (8 visible rows around the recipe cursor): output icon +
// name, inputs as icon + count, dimmed when they cannot be made yet, the cursor row highlighted.
void OwInvUiDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  if (!v->open)
    return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  int x0 = kInvX, y0 = kInvY;
  char info[48];  // World tile of the player, from the saved player context (p is a game player).
  int tx = g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8) / 16, ty = (*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 16) / 16;
  snprintf(info, sizeof(info), "SEED %llu  X %d Y %d", (unsigned long long)g_ow.seed, tx, ty);
  if (v->page) {  // Ticket 039: the crafting page.
    uint8_t stations = OwStationsNear(tx, ty, OwTileAt);
    int pw = kCraftW, px = kCraftX, py = kCraftY;
    uint8_t visible[256];
    int cursor, n = CraftList(v, visible, &cursor), rows = IntMin(n, kCraftRows), start = CraftStart(n, cursor);
    Fill(&c, px - 5, kTabY, pw + 10, 40 + py - kTabY + 4 + rows * (kCell + 2), 0xff10141c);
    Tabs(&c, 1);
    for (int row = 0; row < rows; row++) {
      int i = visible[start + row], y = py + row * (kCell + 2);
      const OwRecipe *r = &kOwRecipes[i];
      bool can = OwCanCraft(v, r, stations);
      Fill(&c, px, y, pw, kCell, i == v->rcursor ? 0xffffd23f : 0xff3a4150);
      Fill(&c, px + 1, y + 1, pw - 2, kCell - 2, can ? 0xff1e222c : 0xff14161c);
      if (can)
        Icon(&c, px + 2, y + 1, r->out);
      else
        IconDim(&c, px + 2, y + 1, r->out);
      Text(&c, px + 16, y + 4, OwItem(r->out)->name, can ? 0xffffffff : 0xff6a6e78);
      if (r->out_count > 1) Number(&c, px + 88, y + 4, r->out_count, 0xffffd23f);
      bool near = !r->station || (stations & (1u << r->station));
      Text(&c, px + 95, y + 4, OwStationName(r->station), near ? 0xff9edcca : 0xffffb765);
      for (int j = 0; j < 3 && r->in[j]; j++) {  // Inputs, right to left: icon + count.
        int ix = px + pw - 27 * (j + 1) + 2;
        bool have = OwInvCount(v, r->in[j]) >= r->in_count[j];
        if (have)
          Icon(&c, ix, y + 1, r->in[j]);
        else
          IconDim(&c, ix, y + 1, r->in[j]);
        Number(&c, ix + 13, y + 4, r->in_count[j], have ? 0xffffffff : 0xff6a6e78);
      }
    }
    int footer = py + 4 + rows * (kCell + 2);
    const OwRecipe *selected = &kOwRecipes[v->rcursor];
    for (int j = 0; j < 3 && selected->in[j]; j++) {
      int id = selected->in[j], have = OwInvCount(v, id);
      snprintf(info, sizeof(info), "%s %d/%d", OwItem(id)->name, have, selected->in_count[j]);
      Text(&c, px, footer + j * 10, info, have >= selected->in_count[j] ? 0xff9edcca : 0xff9097a5);
    }
    snprintf(info, sizeof(info), "%s CRAFT  LEFT RIGHT STATION  %d/%d", OwInputOnPad() ? "A" : "SPACE", cursor + 1, n);
    Text(&c, px, footer + 30, info, 0xffffffff);
    return;
  }
  int key_y = y0 + 5 * kCell + 10;  // Under the worn things.
  int info_y = key_y + kCell + 5;
  Fill(&c, kCraftX - 5, kTabY, kCraftW + 10, info_y + 13 - kTabY, 0xff10141c);
  Tabs(&c, 0);
  for (int i = 0; i < kOwSlots; i++) {
    int sx, sy;
    InvCell(i, &sx, &sy);
    Fill(&c, sx, sy, kCell, kCell, i == v->cursor ? 0xffffd23f : 0xff3a4150);
    Fill(&c, sx + 1, sy + 1, kCell - 2, kCell - 2, i == v->selected ? 0xff4a4220 : 0xff1e222c);
    Stack(&c, sx, sy, v->item[i], v->count[i]);
  }
  const uint8_t gear[kOwGearCells] = {v->equip, v->helm, v->vest, v->acc[0], v->acc[1]};
  static const char *const labels[kOwGearCells] = {"PWR", "HLM", "VST", "AC1", "AC2"};
  for (int i = 0; i < kOwGearCells; i++) {
    int x, ey;
    InvCell(kOwSlots + i, &x, &ey);
    Fill(&c, x, ey, kCell, kCell, v->cursor == 32 + i ? 0xffffd23f : 0xff3a4150);
    Fill(&c, x + 1, ey + 1, kCell - 2, kCell - 2, 0xff1e222c);
    Icon(&c, x + 1, ey + 1, gear[i]);
    Text(&c, x + 16, ey + 3, labels[i], 0xffffffff);
  }
  int focus = v->cursor >= 32 ? gear[v->cursor - 32] : v->item[v->cursor];
  if (focus || v->hcount || v->cursor >= 32)
    snprintf(info, sizeof(info), "%s DEF %d", OwItem(v->hcount ? v->hitem : focus)->name, OwArmor(v));
  for (int i = 0; i < kOwKeyCount; i++) {
    int x = x0 + 1 + i * 16;
    bool held = OwStoryHasKey(OwZonePlayer(p), i + 1);
    const OwItemDef *key = OwItem(kOwItemKey1 + i);
    Fill(&c, x, key_y, kCell, kCell, held ? 0xffffffff : 0xff3a4150);
    Fill(&c, x + 1, key_y + 1, 12, 12, held ? key->body : 0xff1e222c);
    Number(&c, x + 5, key_y + 3, i + 1, held ? key->edge : 0xff757d91);
  }
  if (v->hcount) {  // The held stack rides on the cursor, offset so the slot underneath stays visible.
    int sx, sy;
    InvCell(v->cursor, &sx, &sy);
    sx += 5, sy += 5;
    Fill(&c, sx, sy, kCell, kCell, 0xffffd23f);
    Fill(&c, sx + 1, sy + 1, kCell - 2, kCell - 2, 0xff2c3040);
    Stack(&c, sx, sy, v->hitem, v->hcount);
  }
  Text(&c, x0, info_y, info, 0xffffffff);
}

// Ticket 042: the selector - the outline on the tile a player's next action hits. Read-only, like the rest of
// this file: it asks OwPlayerTarget from the player's saved context and reads the level table directly, so no
// simulation state and no self-check hash changes.
// White: the solid block break would hit with the selected item. Yellow: while that player is mining.
// Light blue: the air tile place could fill (ticket 041: a solid neighbour, and a block item selected).
// Red: a pointer's tile that is out of reach, hidden or not allowed. Nothing otherwise, or with a screen open.

// A `thick` px border of the `size`x`size` box at canvas (x, y), clipped to the picture. Ticket 051: the selector's outline is drawn with it twice - a 1 px dark outer edge plus
// the 2 px colour border - so it reads on any tile.
static void Border(const Canvas *c, int x, int y, int size, int thick, uint32_t color) {
  int x0 = IntMax(x, -c->offset), x1 = IntMin(x + size, 256 + c->offset), y0 = IntMax(y, 0), y1 = IntMin(y + size, 224);
  if (x0 >= x1 || y0 >= y1)
    return;
  for (int ry = y0; ry < y1; ry++) {
    if (ry - y < thick || y + size - 1 - ry < thick) {  // The box's own top/bottom band: the full visible width.
      Fill(c, x0, ry, x1 - x0, 1, color);
    } else {
      for (int t = 0; t < thick; t++) {  // Left/right border columns, `thick` px in from each edge.
        if (x + t >= x0)
          Fill(c, x + t, ry, 1, 1, color);
        if (x + size - 1 - t < x1)
          Fill(c, x + size - 1 - t, ry, 1, 1, color);
      }
    }
  }
}

// The level table index of window tile (tx, ty), or -1 outside the world: the dig code's AimTile.
static int SelTile(int tx, int ty) {
  if (!OwDigAllowed(g_ow.window_x0, tx, ty))
    return -1;
  return (tx >> 4) * 0x1b0 + ty * 16 + (tx & 15);
}

// True when the table entry is solid: anything but the blank tile 0x25, as in the dig code's AimSolid.
static bool SelSolid(int o) {
  return o >= 0 && (blocks_map16_table_lo[o] != 0x25 || blocks_map16_table_hi[o] != 0) &&
         !OwLiquid(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8));
}

void OwSelectorDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  if (v->open || g_ow.dialogue.player[OwZonePlayer(p)].line || !SmwCoopPlayerAlive(p) || *SmwPlayerCtxByte(p, &player_current_state) == 9)
    return;  // The inventory screen is open, or the player is bubbled or dying.
  Canvas world = WorldCanvas(pixels, pitch, width, pixel_scale);
  DrawFortKey(&world, p);
  DrawThrows(&world, p);
  if (OwToolSwingActive(p)) {
    static const int8_t arc[][2] = {{3, -13}, {7, -11}, {11, -8}, {13, -4}, {13, 1}, {11, 7}};
    const OwSwing *swing = &g_ow.swing[p];
    const OwItemDef *item = OwItem(swing->item);
    int phase = 6 * (item->tool.swing_frames - swing->left) / item->tool.swing_frames;
    OwToolRect box = OwToolHitBox(p);
    int dir = (swing->side ? swing->side == 2 : *SmwPlayerCtxByte(p, &player_facing_direction) & 1) ? 1 : -1;
    int x = box.x + (dir < 0 ? box.w : 0) - (int16)mirror_current_layer1_xpos;
    int y = box.y + box.h / 2 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    ToolArt(&world, item, x, y, dir, arc[phase][0], arc[phase][1], false);
  }
  int tx, ty;
  bool aimed = g_ow.acts[p].aimed;  // A pointer always shows its tile, red when nothing can be done there.
  uint32_t color = 0;
  if (OwPlaceTarget(p, &tx, &ty) && OwEditAllowed(p, tx, ty)) {
    int o = SelTile(tx, ty);
    uint8_t item = OwInvSelectedItem(v);
    if (SelSolid(o)) {
      if (item == kOwItemBomb)
        color = 0;
      else if (g_ow.mine_left[p])
        color = 0xffffd23f;  // The mine's own gold, as the progress bar.
      else if (OwMineFrames(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8), item) >= 0)
        color = 0xffffffff;
    } else if (item == kOwItemBomb || item == kOwItemBounceCap) {
      color = o < 0 ? 0 : 0xffa8d8f0;
    } else if (!OwItemIsBlock(item)) {
      if (o >= 0) return;  // Air and nothing to put there.
    } else if (!OwIsNoBuild(g_ow.window_x0 + tx, g_ow.window_y0 + ty) &&
               OwPlaceSupported(tx, ty, item)) {
      color = 0xffa8d8f0;
    }
  }
  if (!color) {
    if (!aimed) return;
    color = 0xffff4040;
  }
  // The tile's screen position: world pixels minus the layer 1 scroll the frame was drawn with. The NMI copies
  // the mirror variables to BG1HOFS/BG1VOFS after the mode body and before the draw, so they are exactly this
  // frame's camera (and the shake offsets BG1VOFS, exactly as it offsets the frame).
  int sx = tx * 16 - (int16)mirror_current_layer1_xpos;  // Review 042: tx and the scroll are both window-relative.
  int sy = ty * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  // The world is drawn zoomed; this is not.
  int x0, y0, x1, y1;
  OwScreenToCanvas(width, SmwLocalCoopZoomQ8(), sx, sy, &x0, &y0);
  OwScreenToCanvas(width, SmwLocalCoopZoomQ8(), sx + 16, sy + 16, &x1, &y1);
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  // Ticket 051: 2 px wide, with a 1 px dark outer edge so it reads on any tile (it was a hard-to-
  // see 1 px line on grass). Dark gray, as the ticket allows for "0xff000000 at 50%".
  Border(&c, x0, y0, x1 - x0, 1, 0xff303030);
  Border(&c, x0 + 1, y0 + 1, x1 - x0 - 2, x1 - x0 < 12 ? 1 : 2, color);
}
