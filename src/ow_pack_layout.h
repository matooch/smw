#ifndef OW_PACK_LAYOUT_H
#define OW_PACK_LAYOUT_H
#include "ow_belt.h"
#include "ow_pack.h"
#include "ow_chest.h"

// A single reader uses the centre. Concurrent readers get fixed corners.
static inline OwHudRect OwPackBounds(int width, int player, bool compact) {
  if (!compact) return (OwHudRect){4, 8, 248, 208};
  return (OwHudRect){player & 1 ? width / 2 : 128 - width / 2, player / 2 * 112, 128, 112};
}

static inline OwHudRect OwPackCell(OwHudRect b, int i) {
  bool small = b.w == 128;
  int pitch = small ? 13 : 22;
  if (i >= kOwSlots)
    return (OwHudRect){b.x + (small ? 109 : 187), b.y + (small ? 16 : 27) + (i - kOwSlots) * (small ? 11 : 18),
                       small ? 14 : 54, small ? 10 : 17};
  return (OwHudRect){b.x + (small ? 4 : 8) + i % 8 * pitch, b.y + (small ? 16 : 27) + i / 8 * pitch,
                     pitch - 1, pitch - 1};
}

static inline OwHudRect OwChestCell(OwHudRect b, int i) {
  bool small = b.w == 128;
  int pitch = small ? 12 : 26;
  int row = i / kChestCols;
  int x = b.x + (b.w - kChestCols * pitch) / 2 + i % kChestCols * pitch;
  int y = b.y + (small ? 13 : 19) + row * pitch;
  if (i >= kChestSlots) y += small ? 22 : 38;
  return (OwHudRect){x, y, pitch - 1, pitch - 1};
}

static inline int OwPackHit(const OwHudRect *cells, int x, int y) {
  for (int i = 1; i < 256; i++)
    if (cells[i].w && OwHudOverlap(cells[i], (OwHudRect){x, y, 1, 1})) return i;
  return 0;
}
#endif
