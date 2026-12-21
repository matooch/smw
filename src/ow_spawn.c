#include "ow_spawn.h"
#include "ow_village.h"
#include "ow_rng.h"
#include <stddef.h>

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
static const OwEnemyDef *const kOwSurfaceTables[kOwBiomeCount] = {
	kOwTablePlains, kOwTableForest, kOwTableDesert, kOwTableSnow,
};

#define OW_ARRAY_N(a) ((int)(sizeof(a) / sizeof((a)[0])))

const OwEnemyDef *OwEnemyTable(int biome, bool underground, int *count)
{
	const OwEnemyDef *t;
	int n;
	if (underground) {
		t = kOwTableUnderground;
		n = OW_ARRAY_N(kOwTableUnderground);
	} else if (biome < 0 || biome >= kOwBiomeCount) {
		if (count) *count = 0;
		return NULL;
	} else {
		t = kOwSurfaceTables[biome];
		n = OW_ARRAY_N(kOwTablePlains);  // every surface table has 3 entries
	}
	if (count) *count = n;
	return t;
}

const OwEnemyDef *OwEnemyBySprite(uint8_t sprite)
{
	int b, i;
	const OwEnemyDef *t;
	for (b = 0; b < kOwBiomeCount; ++b) {
		t = kOwSurfaceTables[b];
		for (i = 0; i < OW_ARRAY_N(kOwTablePlains); ++i)
			if (t[i].sprite == sprite) return &t[i];
	}
	t = kOwTableUnderground;
	for (i = 0; i < OW_ARRAY_N(kOwTableUnderground); ++i)
		if (t[i].sprite == sprite) return &t[i];
	return NULL;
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