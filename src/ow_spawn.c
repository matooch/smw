#include "ow_spawn.h"
#include "ow_hp.h"
#include "ow_gen2.h"
#include "ow_village.h"
#include "ow_rng.h"
#include <stddef.h>

int OwSpawnBiome(uint64_t seed, int x, int y)
{
	int depth;
	OwBiomeId pocket = OwDeepBiomeAt(seed, x, y, &depth);
	if (pocket != kBiomeIdCount) return pocket;
	switch (OwLayerAt(x, y, OwSurface2(seed, x))) {
	case kOwLayerUpperCaverns: return kBiomeIdUpperCaverns;
	case kOwLayerDeepCaverns: return kBiomeIdDeepCaverns;
	case kOwLayerLava: return kBiomeIdLavaLayer;
	default: break;
	}
	switch (OwSurfaceBiome(seed, x)) {
	case kSurfaceForest: return kBiomeIdForest;
	case kSurfaceSky: return kBiomeIdSky;
	case kSurfaceNight: return kBiomeIdNight;
	case kSurfaceKingdom: return kBiomeIdKingdom;
	default: break;
	}
	switch (OwColumnVariant(seed, x)) {
	case kVariantDesert: return kOwBiomeDesert;
	case kVariantSnow: return kOwBiomeSnow;
	default: return kBiomeIdPlains;
	}
}

int OwCaveSpawnRow(const uint8_t *column, int height, int playerRow, bool ceiling)
{
	// Nearest first, favour the upper row on ties. The second free tile
	// is above a walker or below a hanging bat.
	int step = ceiling ? -1 : 1;
	for (int i = 0; i <= 20; i++) {
		int row = playerRow + (i % 2 ? -(i + 1) / 2 : i / 2);
		if (row > 0 && row < height - 1 && column[row] == kSpawnFree &&
		    column[row - step] == kSpawnFree && column[row + step] == kSpawnSolid)
			return row;
	}
	return -1;
}

// BALANCE section 2. Indexed by stock sprite id, independent of habitat.
static const OwEnemyDef kEnemies[256] = {
	[0x0F] = {0x0F, 1, 2, 1, kMatCap, 1, 6},  // Goomba
	[0x04] = {0x04, 2, 3, 2, 91, 1, 3},  // Green Koopa
	[0x05] = {0x05, 3, 3, 2, 91, 1, 3},  // Red Koopa
	[0x06] = {0x06, 3, 4, 2, 91, 1, 3},  // Blue Koopa
	[0x07] = {0x07, 3, 3, 2, 91, 1, 3},  // Yellow Koopa
	[0x09] = {0x09, 3, 3, 3, 92, 1, 3},  // Green Para-Koopa
	[0x10] = {0x10, 2, 2, 2, 92, 1, 4},  // Para-Goomba
	[0xAB] = {0xAB, 4, 4, 3, 111, 1, 4},  // Rex
	[0x71] = {0x71, 3, 4, 3, 92, 1, 2},  // Super Koopa
	[0xBD] = {0xBD, 3, 3, 2, 91, 1, 4},  // Sliding Koopa
	[0x0D] = {0x0D, 2, 6, 3, 30, 1, 3},  // Bob-omb
	[0x91] = {0x91, 10, 7, 7, kMatSilver, 2, 2},  // Chargin' Chuck
	[0x4D] = {0x4D, 4, 4, 3, kMatCoal, 1, 3},  // Monty Mole
	[0x86] = {0x86, 8, 5, 5, 122, 1, 2},  // Wiggler
	[0x13] = {0x13, 3, 4, 3, 91, 1, 4},  // Spiny
	[0x4F] = {0x4F, 4, 4, 3, 90, 2, 2},  // Jumping Piranha
	[0x1E] = {0x1E, 5, 4, 5, 98, 3, 1},  // Lakitu
	[0x70] = {0x70, 6, 4, 4, 90, 2, 2},  // Pokey
	[0x6F] = {0x6F, 5, 6, 5, 95, 1, 3},  // Dino Torch
	[0x11] = {0x11, 4, 4, 3, 91, 1, 2},  // Buzzy Beetle
	[0xBE] = {0xBE, 3, 4, 3, 92, 1, 3},  // Swooper
	[0x2E] = {0x2E, 5, 5, 4, 91, 1, 2},  // Spike Top
	[0xBF] = {0xBF, 12, 6, 6, kMatIron, 2, 2},  // Mega Mole
	[0x99] = {0x99, 4, 4, 4, 113, 1, 2},  // Volcano Lotus
	[0x9A] = {0x9A, 10, 6, 7, 33, 1, 3},  // Sumo Bro
	[0x15] = {0x15, 2, 4, 2, 96, 1, 3},  // Cheep Cheep
	[0xC2] = {0xC2, 3, 5, 3, 96, 1, 3},  // Blurp
	[0xC3] = {0xC3, 9, 7, 6, 97, 1, 4},  // Porcu-Puffer
	[0x37] = {0x37, 5, 5, 4, 94, 1, 3},  // Boo
	[0x38] = {0x38, 3, 5, 3, 94, 1, 5},  // Eerie
	[0xAE] = {0xAE, 8, 6, 7, 94, 2, 2},  // Fishin' Boo
	[0x28] = {0x28, 16, 8, 10, 94, 3, 1},  // Big Boo
	[0x30] = {0x30, 6, 7, 5, 93, 1, 2},  // Dry Bones
	[0x31] = {0x31, 7, 7, 5, 93, 1, 2},  // Bony Beetle
	[0x1F] = {0x1F, 8, 8, 8, kMatGem, 1, 8},  // Magikoopa
};

// BIOME_SHEETS section 1. Zero weight terminates shorter rows.
static const OwSpawnEntry kTables[kOwBiomeCount][4] = {
	[kBiomeIdPlains] = {{0x0F, 6}, {0x04, 3}, {0xAB, 1}},
	[kOwBiomeDesert] = {{0x0D, 3}, {0x70, 3}, {0x07, 3}, {0x6F, 1}},
	[kOwBiomeSnow] = {{0xBD, 4}, {0x06, 3}, {0x11, 3}},
	[kBiomeIdForest] = {{0x0F, 4}, {0x05, 3}, {0x4D, 2}, {0x86, 1}},
	[kBiomeIdSky] = {{0x09, 5}, {0x71, 3}, {0x10, 2}, {0x1E, 1}},
	[kBiomeIdNight] = {{0x10, 4}, {0x07, 3}, {0x99, 2}, {0xAB, 1}},
	[kBiomeIdKingdom] = {{0x0F, 7}, {0x04, 3}},
	[kBiomeIdUpperCaverns] = {{0x11, 5}, {0xBE, 4}, {0x2E, 2}, {0x91, 1}},
	[kBiomeIdDeepCaverns] = {{0x2E, 4}, {0xBE, 3}, {0xBF, 2}, {0x91, 2}},
	[kBiomeIdLavaLayer] = {{0x30, 5}, {0x31, 4}, {0x1F, 1}},
	[kBiomeIdRootHollow] = {{0x4D, 4}, {0x0F, 3}, {0x86, 2}, {0x4F, 2}},
	[kBiomeIdMushroomGrotto] = {{0x10, 4}, {0x99, 3}, {0x0F, 3}, {0x9A, 1}},
	[kBiomeIdFloodedMaze] = {{0x15, 5}, {0xC2, 4}, {0xC3, 1}},
	[kBiomeIdGhostCellar] = {{0x37, 5}, {0x38, 4}, {0xAE, 1}, {0x28, 1}},
	[kBiomeIdCastleRuins] = {{0x30, 5}, {0x31, 3}, {0x1F, 1}},
	[kBiomeIdLavaCave] = {{0x6F, 5}, {0x2E, 3}, {0x11, 2}},
};

const OwSpawnEntry *OwEnemyTable(int biome, int *count)
{
	int n = 0;
	if ((unsigned)biome < kOwBiomeCount)
		while (n < 4 && kTables[biome][n].weight) n++;
	if (count) *count = n;
	return n ? kTables[biome] : NULL;
}

const OwEnemyDef *OwEnemyBySprite(uint8_t sprite)
{
	return kEnemies[sprite].hp ? &kEnemies[sprite] : NULL;
}

int OwContactDamage(uint8_t sprite)
{
	const OwEnemyDef *def = OwEnemyBySprite(sprite);
	return def ? def->damage : kOwHitDamage;
}

// Frame into a seed mix: integer golden-ratio multiply (WORKFLOW rule 7, no floats or clock).
static uint64_t OwSpawnFrameMix(uint32_t frame)
{
	return (uint64_t)frame * 0x9E3779B97F4A7C15ULL;
}

uint8_t OwSpawnPick(uint64_t seed, uint32_t frame, int x, int y, int biome, int alive, bool night)
{
	int count, i, total = 0;
	uint32_t gate, h, roll;
	bool underground = OwUndergroundTable(biome);
	const OwSpawnEntry *t = OwEnemyTable(biome, &count);
	if (t == NULL || count == 0) return 0;
	if (alive < 0) alive = 0;
	if (alive >= (underground || night ? 6 : 4)) return 0;  // cap: 4 day, 6 night, 6 underground
	gate = (night || underground) ? 60 : 120;               // 1 in 120 by day, 1 in 60 else
	h = OwHash3(seed ^ OwSpawnFrameMix(frame), x, y);
	if ((h % gate) != 0 || (!night && !underground && OwVillageAt(seed, x).count)) return 0;
	for (i = 0; i < count; ++i) total += t[i].weight;
	roll = (h / gate) % (uint32_t)total;  // second draw from the same hash
	for (i = 0; i < count; ++i) {
		if (roll < t[i].weight) return t[i].sprite;
		roll -= t[i].weight;
	}
	return t[count - 1].sprite;  // unreachable: every weight is >= 1
}
