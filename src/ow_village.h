#ifndef OW_VILLAGE_H
#define OW_VILLAGE_H

#include "ow_gen2.h"

// Inclusive world bounds. All houses share the village floor row.
typedef struct { int left, right, top; } OwHouse;
typedef struct {
	int left, right, floor, count;  // count == 0 outside a village
	OwHouse houses[6];
} OwVillage;

OwVillage OwVillageAt(uint64_t seed, int x);
int OwNearestVillageStart(uint64_t seed, int x);
void OwWorldChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);

#endif
