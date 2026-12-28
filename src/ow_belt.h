#ifndef OW_BELT_H
#define OW_BELT_H

#include "ow_inv.h"

// Same centred canvas as OwScreenToCanvas. A zero size means the belt yielded to play.
typedef struct { int x, y, w, h; } OwHudRect;
typedef struct { int x, y, size, selected; } OwBelt;

static inline bool OwHudOverlap(OwHudRect a, OwHudRect b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static inline OwBelt OwBeltLayout(int width, int count, int seat, int selected) {
  int size = count == 1 || width >= 368 ? 21 : 15;
  int span = (size + 1) * kOwHotbar - 1;
  int left = (256 - width) / 2 + 1;
  int x = count == 1 ? (256 - span) / 2 : seat & 1 ? 256 - left - span : left;
  int y = count > 2 && seat < 2 ? 36 : 220 - size;
  return (OwBelt){x, y, size, selected};
}

static inline OwHudRect OwBeltCell(OwBelt b, int i) {
  return (OwHudRect){b.x + i * (b.size + 1), b.y - 2 * (i == b.selected), b.size, b.size};
}

static inline int OwBeltHit(OwBelt b, int x, int y) {
  for (int i = 0; b.size && i < kOwHotbar; i++)
    if (OwHudOverlap(OwBeltCell(b, i), (OwHudRect){x, y, 1, 1})) return i + 1;
  return 0;
}

// A wheel's notch may arrive as a tenth of a step or, turned fast, as eight. One event moves one slot at most:
// at once after a pause (a notch), and once a whole step has added up while they stream in (a trackpad).
static inline int OwWheelStep(float *turned, uint32_t *last, uint32_t now, float y) {
  if (!y) return 0;
  bool fresh = now - *last > 30;
  *last = now;
  *turned = fresh ? y : *turned + y;
  if (!fresh && *turned < 1 && *turned > -1) return 0;
  *turned = 0;
  return y > 0 ? 1 : -1;
}

static inline int OwBeltStep(int selected, int steps) {
  return (selected + steps % kOwHotbar + kOwHotbar) % kOwHotbar + 1;
}
#endif
