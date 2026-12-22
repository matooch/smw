#include <stddef.h>
#include "ow_puzzle.h"
#include "ow_items.h"
#include "ow_craft.h"

const OwPart *OwPartAt(const OwPuzzle *q, int x, int y) {
  for (int i = 0; i < q->count; i++) {
    const OwPart *p = &q->parts[i];
    if (p->x == x && y <= p->y && y > p->y - OwPartHeight(p))
      return p;
  }
  return NULL;
}

bool OwPartSolid(const OwPuzzle *q, const OwPart *p) {
  bool on = (q->channels >> p->channel) & 1;
  switch (p->kind) {
  case kPuzzleDoor: return !on;
  case kPuzzleLock: return !p->unlocked;
  case kPuzzleBlock: return on;
  case kPuzzleTimed: return p->remaining != 0;
  default: return true;
  }
}

void OwPuzzleToggle(OwPuzzle *q, unsigned channel) {
  if (channel >= 8) return;
  q->channels ^= 1u << channel;
  if (q->channels & (1u << channel))
    for (int i = 0; i < q->count; i++) {
      OwPart *p = &q->parts[i];
      if (p->channel == channel && p->kind == kPuzzleTimed)
        p->remaining = 60 * p->seconds;
    }
}

bool OwPuzzleTick(OwPart *p) {
  return p->kind == kPuzzleTimed && p->remaining && !--p->remaining;
}

bool OwPuzzleUnlock(OwPart *p, OwInv *inv) {
  if (p->kind != kPuzzleLock || p->unlocked || !OwInvCount(inv, kOwStrongholdKey)) return false;
  OwInvRemove(inv, kOwStrongholdKey, 1);
  p->unlocked = 1;
  return true;
}

bool OwPuzzleMove(OwPuzzle *q, OwPart *p, int dx, int dy, uint8_t tile, bool occupied) {
  bool step = (dy == 1 && dx == 0) || (dy == 0 && (dx == -1 || dx == 1));
  if (p->kind != kPuzzlePush || !step || tile != kMatAir || occupied ||
      p->y + dy >= kOwWorldRows || OwPartAt(q, p->x + dx, p->y + dy))
    return false;
  p->x += dx;
  p->y += dy;
  return true;
}
