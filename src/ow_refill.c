// Coin block refill table (ticket 127). Pure: integer math only, no game headers.
#include "ow_refill.h"

void OwRefillAdd(OwRefill *r, int x, int y, uint32_t day) {
  if (r->count == kOwRefillN) {  // Full: drop the oldest; the table is in hit order.
    for (uint32_t i = 1; i < r->count; i++)
      r->e[i - 1] = r->e[i];
    r->count--;
  }
  r->e[r->count++] = (OwRefillEntry){x, y, day};
}

uint32_t OwRefillDue(OwRefill *r, uint32_t day, OwRefillEntry *out, uint32_t cap) {
  uint32_t n = 0, keep = 0;
  r->day = day;
  for (uint32_t i = 0; i < r->count; i++) {
    if (r->e[i].day < day && n < cap)
      out[n++] = r->e[i];  // Hit on an earlier day: due for the restore.
    else
      r->e[keep++] = r->e[i];  // Same day or later, or out[] is full: kept for a later day.
  }
  r->count = keep;
  return n;
}