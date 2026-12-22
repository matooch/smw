#include "test.h"
#include "ow_spawn.h"
#include "ow_hp.h"
#include "ow_gen2.h"
#include <string.h>

// Runs n spawn calls over varying candidate tiles with alive = 0, tallies every sprite pick.
static int TallyPicks(uint64_t seed, int biome, bool underground, bool night, int n, int tally[256])
{
	int spawns = 0, i;
	for (i = 0; i < n; ++i) {
		uint8_t s = OwSpawnPick(seed, (uint32_t)i, i * 7 - 50000, (i * 13) % 2000 - 1000,
		                        biome, underground, 0, night);
		if (s) { ++spawns; ++tally[s]; }
	}
	return spawns;
}

// True if `sprite` appears in the table (biome, underground).
static int InTable(int biome, bool underground, uint8_t sprite)
{
	int count = 0, i;
	const OwEnemyDef *t = OwEnemyTable(biome, underground, &count);
	for (i = 0; t && i < count; ++i)
		if (t[i].sprite == sprite) return 1;
	return 0;
}

static bool Torch(int x, int y) { return x == -32 && y == -1; }

// The first column of seed 1 in a plains region with this look.
static int Column(OwGenVariant v) {
	int x = 0;
	while (x < 100000 && (OwSurfaceBiome(1, x) != kSurfacePlains || OwColumnVariant(1, x) != v)) x++;
	return x;
}

TEST_MAIN(
	OwHp victim = {0};
	victim.hp = 20;
	victim.armor = 2;
	CHECK(OwContactDamage(0xff) == 4);
	CHECK(OwContactDamage(kOwSprGoomba) == 2);
	CHECK(OwContactDamage(kOwSprKoopaGreen) == 3);
	CHECK(OwContactDamage(kOwSprSpiny) == 5);
	CHECK(!OwHpDamage(&victim, OwContactDamage(kOwSprCharginChuck)) && victim.hp == 14);
	CHECK(OwSpawnNearTorch(-32, 7, Torch));
	CHECK(OwSpawnNearTorch(-25, 2, Torch));
	CHECK(!OwSpawnNearTorch(-24, 0, Torch));
	CHECK(!OwSpawnNearTorch(-32, 8, Torch));
	int i; int biome; int count; int tally[256]; int spawns;
	const OwEnemyDef *t;

	// Seed 1: plains variants and non-plains families with the same variants.
	int meadow = Column(kVariantPlain);
	CHECK(OwSpawnBiome(1, meadow, OwSurface2(1, meadow)) == kOwBiomePlains);
	int desert = Column(kVariantDesert);
	int snow = Column(kVariantSnow);
	CHECK(OwSpawnBiome(1, desert, OwSurface2(1, desert)) == kOwBiomeDesert);
	CHECK(OwSpawnBiome(1, snow, OwSurface2(1, snow)) == kOwBiomeSnow);
	CHECK(OwSpawnBiome(1, -368, 132) == kOwBiomeForest);
	CHECK(OwSpawnBiome(1, -1264, 129) == kOwBiomePlains); // sky
	CHECK(OwSpawnBiome(1, 2448, 136) == kOwBiomePlains);  // night
	CHECK(OwSpawnBiome(1, 1296, 119) == kOwBiomePlains);  // kingdom
	int surface = OwSurface2(1, snow);
	CHECK(OwSpawnBiome(1, snow, surface + 29) == kOwBiomeSnow);
	CHECK(OwSpawnBiome(1, snow, surface + 30) == kOwBiomeCave);
	CHECK(OwSpawnBiome(1, snow, 480) == kOwBiomeCave);

	uint8_t col[27];
	memset(col, kSpawnFree, sizeof(col));
	CHECK(OwCaveSpawnRow(col, 27, 12, false) == -1);
	col[23] = kSpawnSolid;
	CHECK(OwCaveSpawnRow(col, 27, 11, false) == -1);
	CHECK(OwCaveSpawnRow(col, 27, 12, false) == 22);
	col[21] = kSpawnBlocked;
	CHECK(OwCaveSpawnRow(col, 27, 12, false) == -1);
	col[11] = kSpawnSolid;
	CHECK(OwCaveSpawnRow(col, 27, 12, true) == 12);
	CHECK(OwCaveSpawnRow(col, 27, 12, false) == 10);
	col[11] = kSpawnBlocked;
	CHECK(OwCaveSpawnRow(col, 27, 12, false) == -1);
	col[1] = kSpawnSolid;
	CHECK(OwCaveSpawnRow(col, 27, 0, false) == -1);

	// Determinism: identical inputs give an identical result, on every call.
	for (i = 0; i < 1000; ++i) {
		uint8_t a = OwSpawnPick(0xDEADBEEFCAFEULL, (uint32_t)i, i * 3 - 500, i % 97, i % 4, false, 0, false);
		uint8_t b = OwSpawnPick(0xDEADBEEFCAFEULL, (uint32_t)i, i * 3 - 500, i % 97, i % 4, false, 0, false);
		CHECK(a == b);
	}
	CHECK(OwSpawnPick(1, 100, 5, 5, kOwBiomePlains, false, 0, false) ==
	      OwSpawnPick(1, 100, 5, 5, kOwBiomePlains, false, 0, false));
	// Different inputs can differ (the hash actually moves); a fixed sample must contain both.
	{
		int seen0 = 0; int seen1 = 0;
		for (i = 0; i < 100000; ++i) {
			uint8_t s = OwSpawnPick(7, (uint32_t)i, i, i * 5, kOwBiomePlains, false, 0, false);
			seen0 += (s == 0); seen1 += (s != 0);
		}
		CHECK(seen0 > 0 && seen1 > 0);
	}

	// Bad biome: NULL table, count 0, and no pick.
	t = OwEnemyTable(-1, false, &count);
	CHECK(t == NULL && count == 0);
	t = OwEnemyTable(kOwBiomeCount, false, &count);
	CHECK(t == NULL && count == 0);
	CHECK(OwSpawnPick(9, 9, 9, 9, kOwBiomeCount, false, 0, false) == 0);
	CHECK(OwSpawnPick(9, 9, 9, 9, -5, false, 0, false) == 0);

	// Cap respected: day cap 4, night cap 6, underground cap 6; at the cap nothing spawns, and
	// just below it things do (over enough calls that the gate passes at least once).
	{
		int a;
		for (a = 4; a < 200; ++a)
			CHECK(OwSpawnPick(11, (uint32_t)a, a, a * 2, kOwBiomeForest, false, 4, false) == 0);
		for (a = 6; a < 200; ++a)
			CHECK(OwSpawnPick(11, (uint32_t)a, a, a * 2, kOwBiomeForest, false, 6, true) == 0);
		for (a = 6; a < 200; ++a)
			CHECK(OwSpawnPick(11, (uint32_t)a, a, a * 2, 0, true, 6, false) == 0);
		// Below the cap, day and night both spawn sometimes (alive 3 / alive 5).
		memset(tally, 0, sizeof(tally));
		CHECK(TallyPicks(11, kOwBiomeForest, false, false, 100000, tally) > 0);
	}

	CHECK(InTable(kOwBiomePlains, false, kOwSprRex));
	CHECK(InTable(kOwBiomeForest, false, kOwSprMontyMole));
	CHECK(InTable(kOwBiomeDesert, false, kOwSprBuzzyBeetle));
	CHECK(InTable(kOwBiomeSnow, false, kOwSprBuzzyBeetle));
	CHECK(InTable(0, true, kOwSprSwooper) && InTable(0, true, kOwSprDryBones));
	// Every table entry is found by OwEnemyBySprite, with sane HP/damage/weight ranges.
	for (biome = 0; biome < kOwBiomeCount; ++biome) {
		t = OwEnemyTable(biome, false, &count);
		CHECK(t != NULL && count > 0);
		for (i = 0; i < count; ++i) {
			const OwEnemyDef *d = OwEnemyBySprite(t[i].sprite);
			CHECK(d != NULL);
			CHECK(d->hp >= 1 && d->hp <= 6 && d->damage >= 2 && d->damage <= 8 && d->weight >= 1);
		}
	}
	t = OwEnemyTable(0, true, &count);
	CHECK(t != NULL && count == 5 && t[count - 1].sprite == kOwSprCharginChuck && t[count - 1].weight == 1);
	for (i = 0; i < count; ++i) {
		const OwEnemyDef *d = OwEnemyBySprite(t[i].sprite);
		CHECK(d != NULL);
		CHECK(d->hp >= 1 && d->hp <= 6 && d->damage >= 2 && d->damage <= 8 && d->weight >= 1);
	}
	// Not an open-world enemy: NULL. (0x2B is Sumo Lightning in SMW, not a spawnable enemy here.)
	CHECK(OwEnemyBySprite(0) == NULL && OwEnemyBySprite(0x2B) == NULL && OwEnemyBySprite(0xFF) == NULL);

	// Over 100,000 calls per table the pick frequencies roughly follow the weights (+/-20%).
	for (biome = 0; biome < kOwBiomeCount; ++biome) {
		memset(tally, 0, sizeof(tally));
		spawns = TallyPicks(0x5EED0000u + (unsigned)biome, biome, false, false, 100000, tally);
		CHECK(spawns > 0);
		t = OwEnemyTable(biome, false, &count);
		{
			int total = 0;
			for (i = 0; i < count; ++i) total += t[i].weight;
			for (i = 0; i < count; ++i) {
				int expect = spawns * t[i].weight / total;  // integer, >= 50 for every entry here
				int tol = expect / 5;                       // +/-20%, integer
				CHECK(tally[t[i].sprite] >= expect - tol && tally[t[i].sprite] <= expect + tol);
				CHECK(tally[t[i].sprite] > 0);
			}
		}
	}
	// Same for the cave table.
	memset(tally, 0, sizeof(tally));
	spawns = TallyPicks(0x5EED0010u, 0, true, false, 100000, tally);
	CHECK(spawns > 0);
	t = OwEnemyTable(0, true, &count);
	{
		int total = 0;
		for (i = 0; i < count; ++i) total += t[i].weight;
		for (i = 0; i < count; ++i) {
			int expect = spawns * t[i].weight / total;
			int tol = expect / 5;  // +/-20%, integer
			CHECK(tally[t[i].sprite] >= expect - tol && tally[t[i].sprite] <= expect + tol);
			CHECK(tally[t[i].sprite] > 0);
		}
	}

	// Underground tables never return surface-only enemies (Goomba, green Koopa, Rex).
	memset(tally, 0, sizeof(tally));
	spawns = TallyPicks(0x5EED0010u, 0, true, false, 100000, tally);
	CHECK(spawns > 0);
	CHECK(tally[kOwSprGoomba] == 0 && tally[kOwSprKoopaGreen] == 0 && tally[kOwSprRex] == 0);
	// And every surface pick is in its own table.
	for (biome = 0; biome < kOwBiomeCount; ++biome) {
		memset(tally, 0, sizeof(tally));
		spawns = TallyPicks(0x5EED0000u + (unsigned)biome, biome, false, false, 100000, tally);
		CHECK(spawns > 0);
		for (i = 0; i < 256; ++i)
			if (tally[i]) CHECK(InTable(biome, false, (uint8_t)i));
	}

	// Night spawns more often than day: same seed and tiles, more non-zero picks at night.
	{
		int day = TallyPicks(0xBEEF0000u, kOwBiomePlains, false, false, 100000, tally);
		int night = TallyPicks(0xBEEF0000u, kOwBiomePlains, false, true, 100000, tally);
		CHECK(night > day && day > 0);
	}
)