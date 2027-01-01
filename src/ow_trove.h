#ifndef OW_TROVE_H
#define OW_TROVE_H

// Ticket 278: chests scattered over the world and through its caves, in worlds with kOwTroves. Pure: a chest depends on
// its own chunk's tiles and the seed alone, so chunks can be made in any order and on any thread.
#include "ow_chest.h"

enum { kTroveSpare = 64 };  // The last entries of the chest table are for chests the players place.
void OwTroveForget(void);
// Puts the chunk's chests, two at most, over its finished tiles.
void OwTroveChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);
int OwTroveTier(uint64_t seed, int x, int y);  // 0 to 3: deeper and farther from the start is better.
OwChest OwTroveLoot(uint64_t seed, int x, int y);

#endif
