#include "ow_pad.h"
#include "ow_aim.h"

void OwPadWrite(uint8_t *b, const OwPad *p) {
  b[0] = p->act;
  b[1] = p->slot;
  b[2] = p->cell;
  b[3] = (uint8_t)p->ax;
  b[4] = (uint8_t)p->ay;
  b[5] = p->half_lo;
  b[6] = p->half_hi;
  b[7] = p->half_height;
}

OwPad OwPadRead(const uint8_t *b) {
  OwPad p = { b[0] & (kOwActButtons | kOwActAim), b[1] <= 8 ? b[1] : 0, b[2], 0, 0, b[5], b[6], b[7] };
  if (p.act & kOwActAim)
    p.ax = (int8_t)b[3], p.ay = (int8_t)b[4];
  return p;
}

OwPad OwPadFromScript(uint32_t pad) {
  return (OwPad){ .act = pad >> 12 & kOwActButtons, .slot = pad >> 20 & 15 };
}

static int FloorDiv(int64_t a, int64_t b) {
  return (int)(a >= 0 ? a / b : -((-a + b - 1) / b));
}

enum { kRows = 224, kCols = 256 };

// One canvas pixel covers n / d native pixels, d = 224 rows and n = 224 + 2 * zoom, both in 1/256 row.
void OwCanvasToScreen(int width, int zoom_q8, int x, int y, int *sx, int *sy) {
  int64_t d = kRows * 256, n = d + 2 * zoom_q8;
  int px = x + (width - kCols) / 2;
  *sx = FloorDiv((2 * px + 1 - width) * n + kCols * d, 2 * d);  // Pixel centres, from the middle of the picture.
  *sy = FloorDiv((2 * y + 1 - kRows) * n + kRows * d, 2 * d);
}

void OwScreenToCanvas(int width, int zoom_q8, int sx, int sy, int *x, int *y) {
  int64_t d = kRows * 256, n = d + 2 * zoom_q8;
  *x = FloorDiv((2 * sx - kCols) * d + width * n, 2 * n) - (width - kCols) / 2;
  *y = FloorDiv((2 * sy - kRows) * d + kRows * n, 2 * n);
}

int OwTileOf(int px) { return FloorDiv(px, 16); }

static int8_t Clamp127(int v) { return v < -127 ? -127 : v > 127 ? 127 : v; }

void OwPadAim(OwPad *pad, int tx, int ty, int cx, int cy) {
  pad->act |= kOwActAim;
  pad->ax = Clamp127(tx - cx);
  pad->ay = Clamp127(ty - cy);
}

void OwPadStick(OwPad *pad, int x, int y) {
  enum { kDead = 9000, kFull = 32767 };
  if (x * (int64_t)x + y * (int64_t)y < (int64_t)kDead * kDead)
    return;
  int ax = FloorDiv((int64_t)x * kOwReach * 2 + kFull, 2 * kFull), ay = FloorDiv((int64_t)y * kOwReach * 2 + kFull, 2 * kFull);
  while (!OwInReach(ax, ay)) {  // A square-gated stick's corner.
    ax -= (ax > 0) - (ax < 0);
    ay -= (ay > 0) - (ay < 0);
  }
  OwPadAim(pad, ax, ay, 0, 0);
}
