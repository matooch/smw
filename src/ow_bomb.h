#ifndef OW_BOMB_H
#define OW_BOMB_H

#include <stdbool.h>
#include "ow_world.h"

enum { kBombFuse = 180, kBombSlots = 16 };  // One placement per 12 frames.
typedef struct OwBomb {
  int32_t x;  // World tiles, independent of the scrolling window.
  uint16_t y, fuse;
} OwBomb;

typedef struct OwBombRack {
  OwBomb lit[kBombSlots];
  uint32_t pending;
} OwBombRack;

static inline bool OwInBlast(int dx, int dy) {
  return dx >= -32 && dx <= 32 && dy >= -32 && dy <= 32 && dx * dx + dy * dy <= 32 * 32;
}

static inline bool OwBlastProtectedTile(uint8_t tile) {
  return tile == kMatBedrock || tile == kMatCastleStone || (tile >= kMatPlank && tile <= kMatVillageBench);
}

void OwStepBombs(void);
bool OwBlastHitsPlayer(void);

#endif
