#include "ow_spawn.h"
#include "ow_hp.h"
#include "ow_gen2.h"
#include "ow_village.h"
#include "ow_rng.h"
#include <stddef.h>

int OwSpawnBiome(uint64_t seed, int x, int y)
{
	OwBiomeLayer layer = OwLayerAt(x, y, OwSurface2(seed, x));
	if (layer != kOwLayerSurface && layer != kOwLayerAboveSurface)
		return kOwBiomeCave;
	OwSurfaceFamily family = OwSurfaceBiome(seed, x);
	if (family == kSurfaceForest) return kOwBiomeForest;
	if (family == kSurfacePlains) {
		OwGenVariant variant = OwColumnVariant(seed, x);
		if (variant == kVariantDesert) return kOwBiomeDesert;
		if (variant == kVariantSnow) return kOwBiomeSnow;
	}
	return kOwBiomePlains;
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

// Enemy tables (ticket 040). HP stays in 1-6 and damage in 2-8; the cave table skews to the tough
// end ("tougher underground"). weight is the relative spawn chance inside one table.
static const OwEnemyDef kOwTablePlains[] = {
	{ kOwSprGoomba, 1, 2, 6 },
	{ kOwSprKoopaGreen, 2, 3, 3 },
	{ kOwSprRex, 4, 6, 1 },
};
static const OwEnemyDef kOwTableForest[] = {
	{ kOwSprGoomba, 1, 2, 5 },
	{ kOwSprKoopaRed, 3, 4, 3 },
	{ kOwSprMontyMole, 3, 5, 2 },
};
static const OwEnemyDef kOwTableDesert[] = {
	{ kOwSprSpiny, 3, 5, 4 },
	{ kOwSprBobOmb, 1, 7, 3 },
	{ kOwSprBuzzyBeetle, 3, 3, 3 },
};
static const OwEnemyDef kOwTableSnow[] = {
	{ kOwSprBuzzyBeetle, 3, 3, 4 },
	{ kOwSprKoopaRed, 3, 4, 3 },
	{ kOwSprSpiny, 3, 5, 3 },
};
// Cave: Buzzy Beetle, Swooper, Dry Bones, Monty Mole; Chargin' Chuck rare (weight 1 of 14).
static const OwEnemyDef kOwTableUnderground[] = {
	{ kOwSprBuzzyBeetle, 4, 4, 5 },
	{ kOwSprSwooper, 3, 5, 3 },
	{ kOwSprDryBones, 5, 6, 3 },
	{ kOwSprMontyMole, 4, 5, 2 },
	{ kOwSprCharginChuck, 6, 8, 1 },
};
// Placed by hand in the strongholds, never spawned by chance (BALANCE).
static const OwEnemyDef kOwPlaced[] = {
	{ kOwSprParaGoomba, 2, 2, 0 },
	{ kOwSprSumoBro, 10, 6, 0 },
	{ kOwSprCheepCheep, 2, 4, 0 },
};
#define OW_TABLE(a) { a, (int)(sizeof(a) / sizeof((a)[0])) }
static const struct {
	const OwEnemyDef *entries;
	int count;
} kTables[] = {
	[kOwBiomePlains] = OW_TABLE(kOwTablePlains),
	[kOwBiomeForest] = OW_TABLE(kOwTableForest),
	[kOwBiomeDesert] = OW_TABLE(kOwTableDesert),
	[kOwBiomeSnow] = OW_TABLE(kOwTableSnow),
	[kOwBiomeCave] = OW_TABLE(kOwTableUnderground),
};

const OwEnemyDef *OwEnemyTable(int biome, bool underground, int *count)
{
	if (underground) biome = kOwBiomeCave;
	else if ((unsigned)biome >= kOwBiomeCount) {
		if (count) *count = 0;
		return NULL;
	}
	if (count) *count = kTables[biome].count;
	return kTables[biome].entries;
}

const OwEnemyDef *OwEnemyBySprite(uint8_t sprite)
{
	for (int b = 0; b <= kOwBiomeCave; b++)
		for (int i = 0; i < kTables[b].count; i++)
			if (kTables[b].entries[i].sprite == sprite) return &kTables[b].entries[i];
	for (int i = 0; i < (int)(sizeof(kOwPlaced) / sizeof(kOwPlaced[0])); i++)
		if (kOwPlaced[i].sprite == sprite) return &kOwPlaced[i];
	return NULL;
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

uint8_t OwSpawnPick(uint64_t seed, uint32_t frame, int x, int y, int biome, bool underground, int alive, bool night)
{
	int count, i, total = 0;
	uint32_t gate, h, roll;
	const OwEnemyDef *t = OwEnemyTable(biome, underground, &count);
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