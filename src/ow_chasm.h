#ifndef OW_CHASM_H
#define OW_CHASM_H

// Tickets 240-242: deep pits in the overworld, one at most in every kOwChasmRegion columns. Pure functions of the seed
// (and of where the strongholds stand); only worlds with rules 1 and up have them in the ground (ow_village.c).
#include <stdbool.h>
#include "ow_gen2.h"

enum { kOwChasmRegion = 350, kOwChasmBorder = 4, kOwChasmPlaces = 6 };
enum { kChasmSpikes, kChasmLava, kChasmWater };  // OwChasm.floor.

typedef struct OwChasm {
	int left, width;  // The hole: columns left .. left + width - 1.
	int rim;          // The lower of the two surface rows beside it.
	int bottom;       // The deepest row that is not stone: the spikes, or the lowest liquid.
	uint8_t floor, style, hard, places;
	// Ticket 242: the places to stand on the way across, left to right; y is the row stood on.
	int x[kOwChasmPlaces];
	uint8_t w[kOwChasmPlaces];
	int y[kOwChasmPlaces];
} OwChasm;

bool OwChasmIn(uint64_t seed, int region, OwChasm *out);
bool OwChasmAt(uint64_t seed, int x, OwChasm *out);  // The one whose columns, with the border, hold x.
int OwChasmTile(const OwChasm *c, uint64_t seed, int x, int y);  // -1: the chasm changes nothing there.
bool OwChasmOpen(uint64_t seed, int x);  // There is a hole under column x in this world: nothing stands on the surface.
void OwChasmForget(void);                // See OwWorldForget.

#endif
