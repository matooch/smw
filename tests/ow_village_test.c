#include "test.h"
#include "ow_village.h"
#include "ow_world.h"
#include "ow_spawn.h"
#include "ow_items.h"
#include <string.h>

static void CheckVillage(int seed, OwVillage v)
{
	CHECK(v.count >= 3 && v.count <= 6);
	CHECK(v.right - v.left >= 39 && v.right - v.left < 80);
	CHECK(!OwVillageAt(seed, v.left - 1).count && !OwVillageAt(seed, v.right + 1).count);
	int blocks = 0, chests = 0;
	uint8_t chunk[kOwChunk][kOwChunk];
	// Read chunks in reverse order, including negative chunk boundaries.
	for (int x = v.right; x >= v.left; x--) {
		if (x == v.right || (x & 31) == 31)
			OwWorldChunk(seed, x >> 5, v.floor >> 5, chunk);
		int tile = OwGenTile(seed, x, v.floor - 4);
		CHECK(tile == chunk[(v.floor - 4) & 31][x & 31]);
		if (tile == kOwCoinBlock) {
			blocks++;
			int gap = 0;
			for (int i = 1; i < v.count; i++)
				gap |= x > v.houses[i - 1].right && x < v.houses[i].left;
			CHECK(gap);
		}
		OwVillage again = OwVillageAt(seed, x);
		CHECK(!memcmp(&v, &again, sizeof v));
		CHECK(OwSurfaceBiome(seed, x) == kSurfaceKingdom);
		CHECK(OwSurface2(seed, x) == v.floor);
		CHECK(!OwPassable(OwGenTile(seed, x, v.floor)));
		CHECK(OwPassable(OwGenTile(seed, x, v.floor - 1)));
		CHECK(OwPassable(OwGenTile(seed, x, v.floor - 2)));
	}
	CHECK(blocks >= 1 && blocks <= 3);
	for (int i = 0; i < v.count; i++) {
		OwHouse h = v.houses[i];
		CHECK(h.right - h.left >= 5 && h.right - h.left <= 11);
		CHECK(!OwPassable(OwGenTile(seed, h.left, h.top)));
		CHECK(!OwCanBuild(&(OwClaims){0}, 0, &v, h.left, h.top));
		CHECK(v.floor - h.top >= 4 && v.floor - h.top <= 7);
		CHECK(h.left > (i ? v.houses[i - 1].right : v.left) && h.right < v.right);
		int seen[kMatEnd] = {0};
		for (int x = h.left; x <= h.right; x++) {
			CHECK(OwGenTile(seed, x, v.floor) == kMatPlank);
			CHECK(OwGenTile(seed, x, h.top) == kMatRoof);
			for (int y = h.top + 1; y < v.floor; y++) {
				int m = OwGenTile(seed, x, y);
				CHECK(m >= kMatPlank && m <= kMatVillageBench);
				if (x == h.left || x == h.right)
					CHECK(m == (y >= v.floor - 2 ? kMatDoor : kMatPlank));
				else
					CHECK(OwPassable(m));
				if (m < kMatEnd) seen[m]++;
				CHECK(!OwCanBuild(&(OwClaims){0}, 0, &v, x, y));
			}
		}
		CHECK(seen[kMatDoor] == 4 && seen[kMatBackWall] > 0);
		chests += seen[kMatChest];
		CHECK(seen[kMatBed] == 1 && seen[kMatChest] <= 1 && seen[kMatVillageBench] == 1);
	}
	CHECK(chests >= v.count / 3 && chests <= (v.count + 2) / 3);
}

// Ticket 138: names are deterministic, at most 12 letters, all uppercase.
static void CheckName(int seed, int left)
{
	char name[kOwVillageNameSize], again[kOwVillageNameSize];
	OwVillageName(seed, left, name);
	int len = (int)strlen(name);
	CHECK(len > 0 && len <= 12);
	for (int i = 0; i < len; i++)
		CHECK(name[i] >= 'A' && name[i] <= 'Z');
	OwVillageName(seed, left, again);
	CHECK(!strcmp(name, again));
}

static void Run(void)
{
	CHECK(!OwPassable(kOwCoinBlock) && !OwPassable(kOwUsedBlock));
	CHECK(OwDigFrames(kOwCoinBlock, 51) < 0 && OwDigFrames(kOwUsedBlock, 51) < 0);
	int caves = 0;
	for (int x = -128; x < 128; x++)
		for (int y = 128; y < kOwWorldRows; y++) {
			if (OwGenTile(1, x, y) != kOwCoinBlock) continue;
			caves++;
			CHECK(OwGenTile(1, x - 1, y) != kOwCoinBlock && OwGenTile(1, x + 1, y) != kOwCoinBlock);
			CHECK(!OwPassable(OwGenTile(1, x, y + 3)));
			for (int dy = -2; dy <= 2; dy++)
				if (dy) CHECK(OwGenTile(1, x, y + dy) == kOwAir);
		}
	CHECK(caves > 0);
	for (int seed = 1; seed <= 3; seed++) {
		int cols = 0, villages = 0, last = -51000;
		for (int x = -50000; x < 50000; x++) {
			cols += OwSurfaceBiome(seed, x) == kSurfaceKingdom;
			OwVillage v = OwVillageAt(seed, x);
			if (!v.count || x != v.left) continue;
			int center = v.left + (v.right - v.left + 1) / 2;
			CHECK(center - last >= 600);
			last = center;
			villages++;
			CheckVillage(seed, v);
			CheckName(seed, v.left);
		}
		printf("seed %d: %d kingdom columns, %d villages in 100000 columns\n", seed, cols, villages);
		CHECK(cols >= 600 * villages && cols <= 1000 * villages);
		int x = OwNearestVillageStart(seed, 16), night = 0;
		OwVillage home = OwVillageAt(seed, x);
		int trees = 0;
		for (int col = home.left - 80; col < home.left; col++) {
			int surface = OwSurface2(seed, col);
			if (OwGenTile(seed, col, surface - 1) != kMatStalk) continue;
			int row = surface - 1;
			while (OwGenTile(seed, col, row) == kMatStalk) row--;
			CHECK(OwGenTile(seed, col, row) == kMatCap);
			CHECK(surface - row >= 3 && surface - row <= 4);
			trees++;
		}
		CHECK(trees > 0);
		CHECK(home.count);
		for (int f = 0; f < 4096; f++) {
			CHECK(!OwSpawnPick(seed, f, x, 15, kOwBiomePlains, false, 0, false));
			night += !!OwSpawnPick(seed, f, x, 15, kOwBiomePlains, false, 0, true);
		}
		CHECK(night > 0);
	}
}

TEST_MAIN(Run())
