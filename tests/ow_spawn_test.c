#include "test.h"
#include "ow_spawn.h"
#include "ow_hp.h"
#include "ow_gen2.h"
#include "ow_items.h"
#include <string.h>

// Runs n spawn calls over varying candidate tiles with alive = 0, tallies every sprite pick.
static int TallyPicks(uint64_t seed, int biome, bool night, int n, int tally[256])
{
	int spawns = 0, i;
	for (i = 0; i < n; ++i) {
		uint8_t s = OwSpawnPick(seed, (uint32_t)i, i * 7 - 50000, (i * 13) % 2000 - 1000,
		                        biome, 0, night);
		CHECK(s == OwSpawnPick(seed, i, i * 7 - 50000, (i * 13) % 2000 - 1000, biome, 0, night));
		if (s) { ++spawns; ++tally[s]; }
	}
	return spawns;
}

static bool Torch(int x, int y) { return x == -32 && y == -1; }

// The first column of seed 1 in a plains region with this look.
static int Column(OwGenVariant v) {
	int x = 0;
	while (x < 100000 && (OwSurfaceBiome(1, x) != kSurfacePlains || OwColumnVariant(1, x) != v)) x++;
	return x;
}

static void TestWiggler(void) {
	uint8_t status[12] = {0}, id[12] = {0}, table[512];
	id[1] = id[5] = id[11] = kOwSprWiggler;
	status[1] = 1;
	status[6] = status[11] = 8;
	CHECK(OwWigglerBanks(status, id) == 10);
	status[1] = 0;
	CHECK(OwWigglerBanks(status, id) == 8);
	status[5] = 8;
	unsigned banks = OwWigglerBanks(status, id);
	CHECK(banks == 10);
	memset(table, 240, sizeof(table));
	OwShiftWigglerY(table, banks, 64);
	for (int i = 0; i < 512; i++)
		CHECK(table[i] == (i / 128 % 2 && i % 2 ? 48 : 240));
	OwShiftWigglerY(table, banks, -64);
	for (int i = 0; i < 512; i++)
		CHECK(table[i] == 240);
}

TEST_MAIN(
	TestWiggler();
	uint16_t paid = 0;
	CHECK(OwClaimReward(&paid, 11));
	CHECK(OwClaimReward(&paid, 0));
	OwRewardStep(&paid, 11, 9);   // Stunned.
	OwRewardStep(&paid, 11, 11);  // Carried.
	OwRewardStep(&paid, 11, 8);
	CHECK(!OwClaimReward(&paid, 11));  // Woke up and was knocked out again.
	OwRewardStep(&paid, 11, 1);  // A new spawn, even if the empty slot was never observed.
	CHECK(OwClaimReward(&paid, 11));
	CHECK(!OwClaimReward(&paid, 0));
	OwHp victim = {0};
	victim.hp = 20;
	victim.armor = 2;
	CHECK(OwContactDamage(0xff) == 4);
	CHECK(OwContactDamage(kOwSprGoomba) == 2);
	CHECK(OwContactDamage(kOwSprKoopaGreen) == 3);
	CHECK(OwContactDamage(kOwSprSpiny) == 4);
	CHECK(!OwHpDamage(&victim, OwContactDamage(kOwSprCharginChuck)) && victim.hp == 15);
	CHECK(OwSpawnNearTorch(-32, 7, Torch));
	CHECK(OwSpawnNearTorch(-25, 2, Torch));
	CHECK(!OwSpawnNearTorch(-24, 0, Torch));
	CHECK(!OwSpawnNearTorch(-32, 8, Torch));
	int i; int biome; int count; int tally[256]; int spawns;
	const OwSpawnEntry *t;

	// Seed 1: plains variants and non-plains families with the same variants.
	int meadow = Column(kVariantPlain);
	CHECK(OwSpawnBiome(1, meadow, OwSurface2(1, meadow)) == kBiomeIdPlains);
	int desert = Column(kVariantDesert);
	int snow = Column(kVariantSnow);
	CHECK(OwSpawnBiome(1, desert, OwSurface2(1, desert)) == kOwBiomeDesert);
	CHECK(OwSpawnBiome(1, snow, OwSurface2(1, snow)) == kOwBiomeSnow);
	CHECK(OwSpawnBiome(1, -368, 132) == kBiomeIdForest);
	CHECK(OwSpawnBiome(1, -1264, 129) == kBiomeIdSky);
	CHECK(OwSpawnBiome(1, 2448, 136) == kBiomeIdNight);
	CHECK(OwSpawnBiome(1, 1296, 119) == kBiomeIdKingdom);
	int surface = OwSurface2(1, snow);
	CHECK(OwSpawnBiome(1, snow, surface + 29) == kOwBiomeSnow);
	CHECK(OwSpawnBiome(1, snow, surface + 30) == kBiomeIdUpperCaverns);
	CHECK(OwSpawnBiome(1, snow, 480) == kBiomeIdLavaLayer);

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

	CHECK(!OwEnemyTable(-1, &count) && !count);
	CHECK(!OwEnemyTable(kOwBiomeCount, &count) && !count);
	CHECK(!OwEnemyBySprite(0) && !OwEnemyBySprite(0x2b) && !OwEnemyBySprite(255));
	// Pocket interiors take precedence over their ordinary cavern band.
	CHECK(OwSpawnBiome(1, 1880, 221) == kBiomeIdFloodedMaze);
	CHECK(OwSpawnBiome(1, 440, 334) == kBiomeIdGhostCellar);
	CHECK(OwSpawnBiome(1, 171, 340) == kBiomeIdDeepCaverns);
	int registered = 0;
	for (i = 0; i < 256; i++) {
		const OwEnemyDef *d = OwEnemyBySprite(i);
		if (!d) continue;
		registered++;
		CHECK(d->sprite == i && d->hp && d->damage && d->coins);
		CHECK(OwItem(d->item)->kind != kKindNone && d->quantity && d->odds);
	}
	CHECK(registered == 35 && kOwBiomeCount == 16);
	for (biome = 0; biome < kOwBiomeCount; ++biome) {
		t = OwEnemyTable(biome, &count);
		CHECK(t && count >= 2 && count <= 4);
		memset(tally, 0, sizeof(tally));
		spawns = TallyPicks(0x5EED0000u + biome, biome, false, 400000, tally);
		CHECK(spawns > 0);
		int total = 0;
		for (i = 0; i < count; i++) total += t[i].weight;
		for (i = 0; i < count; i++) {
			CHECK(OwEnemyBySprite(t[i].sprite) && t[i].weight);
			int expect = spawns * t[i].weight / total;
			int n = tally[t[i].sprite];
			CHECK(n >= expect - expect / 5 && n <= expect + expect / 5);
			tally[t[i].sprite] = 0;
		}
		for (i = 0; i < 256; i++) CHECK(!tally[i]);
		for (i = 0; i < 1000; i++) {
			CHECK(!OwSpawnPick(11, i, i, i * 2, biome, OwUndergroundTable(biome) ? 6 : 4, false));
			CHECK(!OwSpawnPick(11, i, i, i * 2, biome, 6, true));
		}
	}
	int day = TallyPicks(1, kBiomeIdPlains, false, 100000, tally);
	CHECK(TallyPicks(1, kBiomeIdPlains, true, 100000, tally) > day && day > 0);
)
