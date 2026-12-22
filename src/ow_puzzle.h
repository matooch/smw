#ifndef OW_PUZZLE_H
#define OW_PUZZLE_H

#include <stdbool.h>
#include <stdint.h>
#include "ow_inv.h"

enum { kPuzzleSwitch, kPuzzleBlock, kPuzzleDoor, kPuzzleLock, kPuzzlePush, kPuzzleTimed, kPuzzleKinds };
enum { kPuzzleMax = 64 };

typedef struct OwPart {
  int32_t x;
  uint16_t y, remaining;
  uint8_t kind, channel, seconds, unlocked;
} OwPart;

typedef struct OwPuzzle {
  OwPart parts[kPuzzleMax];
  uint8_t count, channels, reserved[2];
} OwPuzzle;

// World coordinates, bottom cell for two-high doors.
static inline int OwPartHeight(const OwPart *p) {
  return p->kind == kPuzzleDoor || p->kind == kPuzzleLock ? 2 : 1;
}

const OwPart *OwPartAt(const OwPuzzle *q, int x, int y);
bool OwPartSolid(const OwPuzzle *q, const OwPart *p);
void OwPuzzleToggle(OwPuzzle *q, unsigned channel);
bool OwPuzzleUnlock(OwPart *p, OwInv *inv);
bool OwPuzzleMove(OwPuzzle *q, OwPart *p, int dx, int dy, uint8_t tile, bool occupied);
bool OwPuzzleTick(OwPart *p);
void OwPuzzleStep(void);

#endif
