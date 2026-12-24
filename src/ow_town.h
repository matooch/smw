#ifndef OW_TOWN_H
#define OW_TOWN_H
#include "ow_store.h"

// Towns that players found (ticket 190). A town is its banner: it claims kTownReach columns to each side, and is named after
// the first of them, as a village is. Pure, unit-tested in tests/ow_town_test.c.
enum { kTownMax = 8, kTownReach = 48, kTownBeds = 8 };

// No padding: snapshots and hashes take the bytes.
typedef struct { int32_t x, y; uint32_t founder; } OwTownSite;  // The banner's cell, and the global player who placed it.
typedef struct { OwTownSite site[kTownMax]; uint32_t count; } OwTowns;  // In the order they were founded.

int OwTownAt(const OwTowns *t, int x);  // The town that claims column x, or -1.
// Why a banner can't stand at (x, y): NULL if it can, else a line to show.
const char *OwTownRefusal(const OwTowns *t, uint64_t seed, int x, int y);
bool OwTownAdd(OwTowns *t, int x, int y, int founder);  // Refuses a full list and claims that overlap.
void OwTownDrop(OwTowns *t, int i);

// The rooms with a bed in the claim, at most 24 rows from the banner's, west to east; returns how many (up to kTownBeds).
typedef struct { int x, y, needs; } OwTownBed;  // needs: OwHouseCheck's answer.
int OwTownHouses(const OwWorldEdits *edits, uint64_t seed, const OwTownSite *site, OwTownBed out[kTownBeds]);
#endif
