// Open-world hotbar HUD (ticket 016). Not part of the ROM-free unit tests: it uses the menu's font and g_ow.
#include <stdint.h>
#include <stdio.h>
#include "ow_hud.h"
#include "ow_cam.h"
#include "ow_clock.h"
#include "ow_hp.h"
#include "ow_mode.h"
#include "common_rtl.h"
#include "smw_rtl.h"
#include "variables.h"

const uint8_t *GameMenuGlyph(unsigned char ch);  // game_menu.c: 5 columns, bit n = row n.

enum { kCell = 14, kIcon = 12, kBarW = 8 * kCell };
typedef struct Canvas { uint8_t *pixels; int pitch, scale, offset; } Canvas;

static void Fill(const Canvas *c, int x, int y, int w, int h, uint32_t color) {
  x = (x + c->offset) * c->scale, y *= c->scale, w *= c->scale, h *= c->scale;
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

// Original icons (ticket 029): blocks are a flat square with a darker edge (air draws nothing);
// power-up items are simple pictures from Fill - no ROM art.
static void Icon(const Canvas *c, int x, int y, int item) {
  static const uint32_t body[] = {0, 0xff5fb83c, 0xff8a5a30, 0xff8c8f96}, edge[] = {0, 0xff2f6a1a, 0xff4a2d14, 0xff4b4e55};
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
  if (item <= 0 || item >= kOwTileCount)
    return;
  Fill(c, x, y, kIcon, kIcon, edge[item]);
  Fill(c, x + 1, y + 1, kIcon - 2, kIcon - 2, body[item]);
  if (item == kOwGrass)
    Fill(c, x + 1, y + 6, kIcon - 2, kIcon - 7, 0xff8a5a30);  // Grass on a dirt body.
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

void OwHudDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  if (count > 4)
    count = 4;
  for (int i = 0; i < count && first + i < 4; i++) {
    const OwInv *v = &g_ow.inv[first + i];
    // One bar is centred; two or more form a left/right column pair, filling rows upward.
    int x = count == 1 ? (256 - kBarW) / 2 : i % 2 ? 256 - 8 - kBarW : 8;
    int y = 224 - 4 - kCell - i / 2 * (kCell + 3);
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
    int hy = y - 2 - kHeartH - 1;  // Above the bar's backdrop, inside its width.
    Hearts(&c, x, hy, g_ow.hp[first + i].hp);
    // Ticket 049: the sun or moon left of the heart row, which is centred in the bar: its
    // first heart sits at x + 3, so the 8 px icon goes at x - 6, one pixel clear of it.
    DayIcon(&c, x + (kBarW - (kOwMaxHp / 2 * (kHeartW + kHeartGap) - kHeartGap)) / 2 - kDayIcon - 1, hy - 1);
  }
  const char *cam = OwCamText();
  if (cam) {  // SMW_OW_CAMTUNE: the live camera values, with lines showing the up/down thresholds.
    Fill(&c, 0, g_ow_cam.up, 6, 1, 0xff40ff40), Fill(&c, 0, g_ow_cam.down, 6, 1, 0xffff4040);
    Text(&c, 8, 8, cam, 0xffffffff);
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

// Inventory screen (ticket 017) of player p: 4 rows x 8, hotbar on top, cursor, held stack, info strip below,
// and the equip cell (ticket 030) under the grid.
void OwInvUiDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  if (!v->open)
    return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  int x0 = (256 - kBarW) / 2, y0 = 40;
  int ex = x0, ey = y0 + 4 * kCell + 6;  // Equip cell: one cell below the grid, left-aligned.
  int info_y = ey + kCell + 5;
  Fill(&c, x0 - 6, y0 - 6, kBarW + 12, info_y + 13 - (y0 - 6), 0xff10141c);
  for (int i = 0; i < kOwSlots; i++) {
    int sx = x0 + i % 8 * kCell, sy = y0 + i / 8 * kCell + (i >= 8) * 3;  // A gap under the hotbar row.
    Fill(&c, sx, sy, kCell, kCell, i == v->cursor ? 0xffffd23f : 0xff3a4150);
    Fill(&c, sx + 1, sy + 1, kCell - 2, kCell - 2, i == v->selected ? 0xff4a4220 : 0xff1e222c);
    Stack(&c, sx, sy, v->item[i], v->count[i]);
  }
  Fill(&c, ex, ey, kCell, kCell, v->cursor == 32 ? 0xffffd23f : 0xff3a4150);  // The equip cell, with its label.
  Fill(&c, ex + 1, ey + 1, kCell - 2, kCell - 2, 0xff1e222c);
  Icon(&c, ex + 1, ey + 1, v->equip);
  Text(&c, ex + kCell + 4, ey + 3, "EQUIP", 0xffffffff);
  if (v->hcount) {  // The held stack rides on the cursor, offset so the slot underneath stays visible.
    int sx = v->cursor == 32 ? ex + 5 : x0 + v->cursor % 8 * kCell + 5;
    int sy = v->cursor == 32 ? ey + 5 : y0 + v->cursor / 8 * kCell + (v->cursor >= 8) * 3 + 5;
    Fill(&c, sx, sy, kCell, kCell, 0xffffd23f);
    Fill(&c, sx + 1, sy + 1, kCell - 2, kCell - 2, 0xff2c3040);
    Stack(&c, sx, sy, v->hitem, v->hcount);
  }
  char info[48];  // World tile of the player, from the saved player context (p is a game player).
  int tx = g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8) / 16, ty = (*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 16) / 16;
  snprintf(info, sizeof(info), "SEED %llu  X %d Y %d", (unsigned long long)g_ow.seed, tx, ty);
  Text(&c, x0, info_y, info, 0xffffffff);
}
