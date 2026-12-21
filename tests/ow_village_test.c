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
	// Read chunks in reverse order, including negative chunk boundaries.
	for (int x = v.right; x >= v.left; x--) {
		OwVillage again = OwVillageAt(seed, x);
		CHECK(!memcmp(&v, &again, sizeof v));
		CHECK(OwSurfaceBiome(seed, x) == kSurfaceKingdom);
		CHECK(OwSurface2(seed, x) == v.floor);
		CHECK(!OwPassable(OwGenTile(seed, x, v.floor)));
		CHECK(OwPassable(OwGenTile(seed, x, v.floor - 1)));
		CHECK(OwPassable(OwGenTile(seed, x, v.floor - 2)));
	}
	for (int i = 0; i < v.count; i++) {
		OwHouse h = v.houses[i];
		CHECK(h.right - h.left >= 5 && h.right - h.left <= 11);
		CHECK(!OwPassable(OwGenTile(seed, h.left, h.top)));
		CHECK(OwDigFrames(kMatRoof, 51) < 0 && OwDigFrames(kMatPlank, 51) < 0);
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
				CHECK(OwDigFrames(m, 51) < 0);
			}
		}
		CHECK(seen[kMatDoor] == 4 && seen[kMatBackWall] > 0);
		CHECK(seen[kMatBed] == 1 && seen[kMatChest] == 1 && seen[kMatVillageBench] == 1);
	}
}

static void Run(void)
{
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
			CHECK(surface - row >= 4 && surface - row <= 6);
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
