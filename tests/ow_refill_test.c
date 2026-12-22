// Ticket 127: the coin block refill table - add, cap drops the oldest, restore on the next day. Pure; no game headers.
#include "test.h"
#include "ow_refill.h"

TEST_MAIN(
	// Zero-initialised is the empty table.
	OwRefill r = {0};
	CHECK(r.count == 0 && r.day == 0);
	OwRefillEntry out[kOwRefillN];
	// Add: entries come back in hit order, with any coordinates and the day of the hit.
	OwRefillAdd(&r, 10, 20, 3);
	OwRefillAdd(&r, -5, 300, 3);
	CHECK(r.count == 2);
	CHECK(r.e[0].x == 10 && r.e[0].y == 20 && r.e[0].day == 3);
	CHECK(r.e[1].x == -5 && r.e[1].y == 300 && r.e[1].day == 3);
	// The same day is not a new day: nothing is due yet, and the table is untouched.
	CHECK(OwRefillDue(&r, 3, out, kOwRefillN) == 0);
	CHECK(r.count == 2 && r.day == 3);
	// A new day: both entries are due, and they are gone from the table.
	CHECK(OwRefillDue(&r, 4, out, kOwRefillN) == 2);
	CHECK(out[0].x == 10 && out[0].day == 3 && out[1].x == -5);
	CHECK(r.count == 0);
	// Entries from the current day or later are kept until their own day comes.
	OwRefillAdd(&r, 1, 1, 5);
	OwRefillAdd(&r, 2, 2, 6);
	CHECK(OwRefillDue(&r, 5, out, kOwRefillN) == 0);  // Hit today: not due until a new day.
	CHECK(r.count == 2 && r.day == 5);
	CHECK(OwRefillDue(&r, 6, out, kOwRefillN) == 1);  // A new day: the day 5 entry is due.
	CHECK(out[0].x == 1 && out[0].day == 5);
	CHECK(r.count == 1 && r.e[0].x == 2 && r.e[0].day == 6 && r.day == 6);
	CHECK(OwRefillDue(&r, 7, out, kOwRefillN) == 1 && out[0].x == 2);
	CHECK(r.count == 0);
	// Cap: the 257th hit drops the oldest entry, the newest is appended.
	r = (OwRefill){0};
	for (uint32_t i = 0; i < kOwRefillN; i++)
		OwRefillAdd(&r, (int)i, 0, 1);
	CHECK(r.count == kOwRefillN && r.e[0].x == 0 && r.e[kOwRefillN - 1].x == (int)kOwRefillN - 1);
	OwRefillAdd(&r, 999, 0, 1);
	CHECK(r.count == kOwRefillN);
	CHECK(r.e[0].x == 1 && r.e[kOwRefillN - 1].x == 999);  // The oldest (column 0) dropped.
	// Restore on the next day after a cap: all 256 are due.
	CHECK(OwRefillDue(&r, 2, out, kOwRefillN) == kOwRefillN);
	CHECK(r.count == 0);
	// A cap too small for the due entries: they stay in the table for a later day.
	r = (OwRefill){0};
	OwRefillAdd(&r, 7, 7, 1);
	CHECK(OwRefillDue(&r, 2, out, 0) == 0);
	CHECK(r.count == 1 && r.e[0].x == 7);
	CHECK(OwRefillDue(&r, 2, out, kOwRefillN) == 1 && out[0].x == 7);
	CHECK(r.count == 0);
)