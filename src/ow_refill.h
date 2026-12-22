#ifndef OW_REFILL_H
#define OW_REFILL_H

// Coin block refill (ticket 127): a coin block the generator placed turns back into a coin
// block once a new in-game day has begun since it was hit, so hits cannot be farmed. This is
// the table of hits awaiting the refill: (x, y, day of the hit). Pure: integer math only, no
// game headers; unit-tested in tests/ow_refill_test.c. The table is fixed-size and
// zero-initialised and lives in g_ow (src/ow_mode.h), so the rollback snapshot and the
// gameplay hash cover it.
#include <stdint.h>

enum { kOwRefillN = 256 };  // Cap on awaiting hits; the oldest entry drops when the table is full.

// World column and row of the hit block, and the day number (g_ow.clock / kOwDayFrames) it was hit on.
typedef struct OwRefillEntry { int32_t x, y; uint32_t day; } OwRefillEntry;

typedef struct OwRefill {
  uint32_t day;    // The day the last restore ran for; entries from earlier days were handled then.
  uint32_t count;  // Entries in use, e[0..count-1], oldest first.
  OwRefillEntry e[kOwRefillN];
} OwRefill;

// Records a hit on day `day`. Drops the oldest entry (e[0]) when the table is full.
void OwRefillAdd(OwRefill *r, int x, int y, uint32_t day);
// The restore for day `day`: moves the entries hit before `day` into out (up to cap) and keeps
// the rest (same day or later, and any that did not fit into out), latching r->day = day.
// Returns how many entries were moved; the caller restores them and they are gone.
uint32_t OwRefillDue(OwRefill *r, uint32_t day, OwRefillEntry *out, uint32_t cap);

#endif