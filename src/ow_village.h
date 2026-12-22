#ifndef OW_VILLAGE_H
#define OW_VILLAGE_H

#include "ow_gen2.h"
#include <stdbool.h>

// Inclusive world bounds. All houses share the village floor row.
typedef struct { int left, right, top; } OwHouse;
typedef struct {
	int left, right, floor, count;  // count == 0 outside a village
	OwHouse houses[6];
} OwVillage;

// Indexed by global player. Zero means unclaimed, otherwise house index + 1.
typedef struct {
	int32_t left[4];
	uint8_t house[4];
} OwClaims;

// Per-player bed respawn point (ticket 133): the world tile of the bed the player slept in.
// Valid means the point may be used; a respawn checks the tile is still a bed.
typedef struct {
	int32_t x[4];
	int32_t y[4];
	uint8_t valid[4];
} OwBeds;

bool OwClaim(OwClaims *claims, int player, const OwVillage *v, int x);
bool OwCanBuild(const OwClaims *claims, int player, const OwVillage *v, int x, int y);
OwVillage OwVillageAt(uint64_t seed, int x);
OwVillage OwOutpostAt(uint64_t seed, int x);
OwVillage OwNearestOutpost(uint64_t seed, int x);
int OwNearestVillageStart(uint64_t seed, int x);
void OwWorldChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);

#endif
