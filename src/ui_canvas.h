#ifndef UI_CANVAS_H
#define UI_CANVAS_H
#include "common_rtl.h"
#include "ow_panes.h"

// A world canvas (width set) takes positions on the native screen and follows the zoom, clipped to the picture.
typedef struct Canvas { uint8_t *pixels; int pitch, scale, offset, width, zoom_q8; OwPane crop; } Canvas;

// A native position from the middle of the picture to output pixels.
static int Zoomed(const Canvas *c, int from_middle, int size) {
  int64_t d = 224 * 256, n = d + 2 * c->zoom_q8;
  int64_t v = 2 * from_middle * d * c->scale + size * n * c->scale;
  return v < 0 ? 0 : (int)(v / (2 * n));
}

static void Fill(const Canvas *c, int x, int y, int w, int h, uint32_t color) {
  if (c->crop.w) {
    OwPane src = c->crop;
    int width = c->width * c->scale, height = 224 * c->scale;
    int right = IntMin(width, OwPaneEdge(x + w, src.x, src.w, width));
    int bottom = IntMin(height, OwPaneEdge(y + h, src.y, src.h, height));
    x = IntMax(0, OwPaneEdge(x, src.x, src.w, width));
    y = IntMax(0, OwPaneEdge(y, src.y, src.h, height));
    w = right - x, h = bottom - y;
    if (w <= 0 || h <= 0) return;
  } else if (c->width) {
    int right = IntMin(Zoomed(c, x + w - 128, c->width), c->width * c->scale);
    int bottom = IntMin(Zoomed(c, y + h - 112, 224), 224 * c->scale);
    x = Zoomed(c, x - 128, c->width), y = Zoomed(c, y - 112, 224);
    w = right - x, h = bottom - y;
  } else {
    int right = IntMin(256 + c->offset, x + w), bottom = IntMin(224, y + h);
    x = IntMax(-c->offset, x), y = IntMax(0, y);
    w = right - x, h = bottom - y;
    if (w <= 0 || h <= 0) return;
    x = (x + c->offset) * c->scale, y *= c->scale, w *= c->scale, h *= c->scale;
  }
  for (int row = 0; row < h; row++) {
    uint32_t *out = (uint32_t *)(c->pixels + (y + row) * c->pitch) + x;
    for (int col = 0; col < w; col++)
      out[col] = color;
  }
}

static const uint32_t Ink = 0xff211928, Plum = 0xff392839, Rim = 0xff754352, Milk = 0xfffff2d6,
                      Mint = 0xff87e6bf, Gold = 0xffffcc6b, Rose = 0xffff957e, Fog = 0xffd7bdba;

static void Plate(const Canvas *c, int x, int y, int w, int h, bool focus) {
  Fill(c, x + 2, y, w - 4, h, Ink);
  Fill(c, x, y + 2, w, h - 4, Ink);
  Fill(c, x + 1, y + 1, w - 2, h - 2, focus ? Gold : Rim);
  Fill(c, x + 2, y + 2, w - 4, h - 4, Plum);
  if (focus) Fill(c, x + w / 2 - 2, y, 5, 3, Gold);
  else if (w >= 40) Fill(c, x + 5, y + 1, 8, 1, Gold);
}

const uint8_t *GameMenuGlyph(unsigned char ch);
// A controller's face button, 9x9. Codes 020 to 033: bottom, right, left and top one of an Xbox, a Nintendo and a PlayStation pad.
static void PadBadge(const Canvas *c, int x, int y, int code, int scale) {
  static const struct { char letter; uint32_t disc, ink; } kBadges[] = {
    {'A', 0xff5fc04a, 0xff211928}, {'B', 0xffe4544c, 0xffffffff}, {'X', 0xff3f86e8, 0xffffffff}, {'Y', 0xfff4c03a, 0xff211928},
    {'B', 0xfff4f0ea, 0xff211928}, {'A', 0xfff4f0ea, 0xff211928}, {'Y', 0xfff4f0ea, 0xff211928}, {'X', 0xfff4f0ea, 0xff211928},
    {0, 0xff4a5078, 0xff8fb4ff}, {1, 0xff4a5078, 0xffff7a78}, {2, 0xff4a5078, 0xfff29ae0}, {3, 0xff4a5078, 0xff5fe0b4},
  };
  static const uint8_t kShapes[4][5] = {  // Cross, circle, square, triangle.
    {0x22,0x14,0x08,0x14,0x22}, {0x1c,0x22,0x22,0x22,0x1c}, {0x3e,0x22,0x22,0x22,0x3e}, {0x20,0x38,0x26,0x38,0x20},
  };
  static const uint8_t kInset[9] = {2, 1, 0, 0, 0, 0, 0, 1, 2};
  int letter = kBadges[code].letter;
  for (int row = 0; row < 9; row++)
    Fill(c, x + kInset[row] * scale, y + (row - 1) * scale, (9 - 2 * kInset[row]) * scale, scale, kBadges[code].disc);
  const uint8_t *glyph = letter < 4 ? kShapes[letter] : GameMenuGlyph(letter);
  for (int col = 0; col < 5; col++)
    for (int row = 0; row < 7; row++)
      if (glyph[col] & (1 << row))
        Fill(c, x + (col + 2) * scale, y + row * scale, scale, scale, kBadges[code].ink);
}

static void UiText(const Canvas *c, int x, int y, const char *text, int count, int scale, uint32_t color) {
  for (; *text && count > 0; --count, ++text, x += 6 * scale) {
    if (*text >= 020 && *text <= 037) {
      if (*text <= 033) PadBadge(c, x, y, *text - 020, scale);
      continue;  // 037 fills up a badge's second place.
    }
    const uint8_t *glyph = GameMenuGlyph((unsigned char)*text);
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (glyph[col] & (1 << row))
          Fill(c, x + col * scale, y + row * scale, scale, scale, color);
  }
}

#endif
