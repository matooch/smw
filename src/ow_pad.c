#include "ow_pad.h"
#include "ow_aim.h"
#include "ow_look.h"
#include "ow_emote.h"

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
  int look = b[1] - kOwPadLook, emote = look - kOwPadEmote;
  bool valid = b[1] <= 8 || (look > 0 && look <= kLooks) || (unsigned)(b[1] - kOwPadExtra) < kExtras ||
               (emote > 0 && emote <= kOwEmotes);
  OwPad p = { b[0] & (kOwActButtons | kOwActAim), valid ? b[1] : 0, b[2], 0, 0, b[5], b[6], b[7] };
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

static int8_t StepBy(int v, int by) {
  v += by;
  return v < -kOwStepReach ? -kOwStepReach : v > kOwStepReach ? kOwStepReach : v;
}

void OwSelectorStep(OwSelector *s, int x, int y, bool facing_right) {
  enum { kOn = 16000, kOff = 10000 };
  int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, most = ax > ay ? ax : ay;
  if (most < (s->dir ? kOff : kOn)) {
    s->dir = s->wait = 0;
    return;
  }
  uint8_t dir = ax > ay ? x > 0 ? 1 : 2 : y > 0 ? 3 : 4;
  if (dir == s->dir && --s->wait)
    return;
  s->wait = dir == s->dir ? kSelectorRepeat : kSelectorDelay;
  s->dir = dir;
  if (dir <= 2) s->ahead = StepBy(s->ahead, (dir == 1) == facing_right ? 1 : -1);
  else s->down = StepBy(s->down, dir == 3 ? 1 : -1);
}

void OwPadSelector(OwPad *pad, const OwSelector *s) {
  OwPadAim(pad, s->ahead, s->down, 0, 0);
  pad->half_hi |= kOwPadStepped;
}

bool OwPadSeats(int players, unsigned connected, int pads[4]) {
  int n = 0, next = 0;
  for (int i = 0; i < 4; i++) n += connected >> i & 1;
  for (int p = 0; p < players; p++) {
    if (!p && n < players) {
      pads[p] = kOwKeyboard;
      continue;
    }
    while (next < 4 && !(connected >> next & 1)) next++;
    pads[p] = next < 4 ? next++ : kOwMissingPad;
  }
  return n + 1 >= players;
}
