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
void OwChasmForget(void);                // See OwWorldForget: chasms and chambers.

// Ticket 243: a room underground, rows 190-400, with lava or spikes for a floor, a safe step at each end, places to jump
// between them and something worth the way at the far end. One at most in every kOwChamberRegion columns.
enum { kOwChamberRegion = 300 };
enum { kChamberCoins, kChamberOre, kChamberChest };  // OwChamber.reward.
typedef struct OwChamber {
	int left, top, width, height;  // The air inside.
	int step;                      // The row both safe steps are stood on.
	uint8_t lava, reward, far_right;
	int8_t tunnel;                 // Columns dug from the near end to a cave; 0: none, found by digging.
	OwChasm way;                   // The places between the steps (x, w, y).
} OwChamber;
bool OwChamberIn(uint64_t seed, int region, OwChamber *out);
int OwChamberTile(const OwChamber *c, uint64_t seed, int x, int y);  // -1: the chamber changes nothing there.

#endif
