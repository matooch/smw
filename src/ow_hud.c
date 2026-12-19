// Open-world hotbar HUD (ticket 016). Not part of the ROM-free unit tests: it uses the menu's font and g_ow.
#include <stdint.h>
#include <stdio.h>
#include "ow_hud.h"
#include "ow_mode.h"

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

static void Number(const Canvas *c, int x, int y, int n, uint32_t color) {
  char text[4];
  snprintf(text, sizeof(text), "%d", n);
  for (const char *p = text; *p; p++, x += 6) {
    const uint8_t *g = GameMenuGlyph((unsigned char)*p);
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] & (1 << row))
          Fill(c, x + col, y + row, 1, 1, color);
  }
}

// Original icons: a flat square with a darker edge (air draws nothing).
static void Icon(const Canvas *c, int x, int y, int item) {
  static const uint32_t body[] = {0, 0xff5fb83c, 0xff8a5a30, 0xff8c8f96}, edge[] = {0, 0xff2f6a1a, 0xff4a2d14, 0xff4b4e55};
  if (item <= 0 || item >= kOwTileCount)
    return;
  Fill(c, x, y, kIcon, kIcon, edge[item]);
  Fill(c, x + 1, y + 1, kIcon - 2, kIcon - 2, body[item]);
  if (item == kOwGrass)
    Fill(c, x + 1, y + 6, kIcon - 2, kIcon - 7, 0xff8a5a30);  // Grass on a dirt body.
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
  }
}
