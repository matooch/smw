#ifndef OW_GEN2_H
#define OW_GEN2_H

// Open-world chunk generator v2 (ticket 034, unbounded width in 054). Pure
// function of (seed, x, y): every tile depends only on those three values, so
// chunks join seamlessly and generation is deterministic on every platform.
// Integers only (WORKFLOW rule 7). Not connected to the game yet (the game
// still uses the old 2048-wide ow_gen.c world). See ow_gen2.c for the layers.
//
// The world is unbounded across (ticket 054): chunk cx is an int32 in
// [kOwGen2MinCx, kOwGen2MaxCx] (= tile x in [-1,000,000, 999,999]); depth
// stays kOwWorld2H rows. No side walls; the bedrock floor remains.
#include <stdint.h>

enum {
	kOwChunk = 32,
	kOwWorld2H = 512,
	kOwGen2MinCx = -31250,  // Leftmost chunk column (tile x = -1,000,000).
	kOwGen2MaxCx = 31249    // Rightmost chunk column (tile x = 1,000,031).
};

typedef enum OwMat {
	kMatAir, kMatGrass, kMatDirt, kMatStone, kMatSand, kMatGravel, kMatClay, kMatMud, kMatSnow,
	kMatIce, kMatCopper, kMatIron, kMatSilver, kMatGold, kMatGem, kMatBedrock, kMatCount
} OwMat;

typedef enum OwBiome { kBiomePlains, kBiomeForest, kBiomeDesert, kBiomeSnow, kBiomeCount } OwBiome;

OwBiome OwBiomeAt(uint64_t seed, int x);   // Surface biome of column x.
int     OwSurface2(uint64_t seed, int x);  // Surface row (0 = top of world).
void    OwGenChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);  // out[row][col], material ids.

#endif
