#ifndef OW_TALLY_H
#define OW_TALLY_H

// Ticket 275: "DIRT +3". What came into a player's pack, worked out from the totals between shown frames, so it
// is only a picture: nothing of it is in g_ow. Pure: unit-tested in tests/ow_tally_test.c.
#include "ow_inv.h"
#include "ow_items.h"

// Times are in clock frames. Kind 0 is coins; the others are item ids.
enum { kTallyKinds = kOwItemIdMax + 1, kTallyLines = 4, kTallyShow = 180, kTallyRollback = 30, kTallyGap = 120 };

typedef struct OwTallyLine { uint8_t item; int n; uint32_t at; } OwTallyLine;

typedef struct OwTally {
  uint32_t clock;
  bool live, muted;
  uint8_t lines;
  OwTallyLine line[kTallyLines];  // Top to bottom: a new one goes underneath.
  int have[kTallyKinds], owed[kTallyKinds];
  uint32_t got[kTallyKinds], lost[kTallyKinds];  // Clock + 1 of the last gain and the last taken back gain, 0 = never.
} OwTally;

// `muted`: a trade or crafting screen is open, what arrives is not a find. `hidden`: the lines are not on the
// screen now, so their time stands still. A jump of the clock (another world, a join) starts afresh.
void OwTallyUpdate(OwTally *t, uint32_t clock, const OwInv *v, uint32_t coins, bool muted, bool hidden);

#endif
