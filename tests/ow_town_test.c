#include "test.h"
#include <string.h>
#include "ow_house.h"
#include "ow_items.h"
#include "ow_town.h"
#include "ow_village.h"

static void Draw(OwWorldEdits *s, int x, int y, const char *art) {
	for (int i = x; *art; art++) {
		if (*art == '/') {
			i = x, y++;
			continue;
		}
		OwStoreSet(s, i, y, *art == '#' ? kOwPlank : *art == 'D' ? kOwDoor : *art == 'B' ? kOwBed : *art == 'i' ? kOwTorch : kOwAir);
		OwWallSet(s, i++, y, kOwItemStoneWall);
	}
}

static void TestTowns(void) {
	enum { seed = 1234 };
	OwTowns t = {0};
	OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 16));
	// A claim keeps clear of a village on both sides and of other towns.
	int free = v.right + kTownReach + 1;
	CHECK(OwTownRefusal(&t, seed, v.left + 5, v.floor - 1) && OwTownRefusal(&t, seed, v.right + kTownReach, v.floor - 1) && OwTownRefusal(&t, seed, v.left - kTownReach, v.floor - 1));
	CHECK(!OwTownRefusal(&t, seed, free, OwSurface2(seed, free) - 1));
	CHECK(OwTownRefusal(&t, seed, free, OwSurface2(seed, free) + 40));
	CHECK(OwTownAdd(&t, free, 100, 3) && !OwTownAdd(&t, free + 2 * kTownReach, 100, 1) && OwTownRefusal(&t, seed, free + 2 * kTownReach, 100));
	CHECK(OwTownAdd(&t, free + 2 * kTownReach + 1, 100, 1) && t.count == 2);
	CHECK(OwTownAt(&t, free - kTownReach) == 0 && OwTownAt(&t, free + kTownReach) == 0 && OwTownAt(&t, free + kTownReach + 1) == 1 && OwTownAt(&t, free - kTownReach - 1) == -1);
	OwTownDrop(&t, 0);
	CHECK(t.count == 1 && t.site[0].founder == 1 && !t.site[1].x && OwTownAt(&t, free) == -1);
	for (int i = 1; i < kTownMax; i++) CHECK(OwTownAdd(&t, 100000 + 200 * i, 100, 0));
	CHECK(!OwTownAdd(&t, 0, 100, 0) && OwTownRefusal(&t, seed, 200000, 100));
	// The banner lists each house once and says what it lacks.
	OwWorldEdits s = {0};
	OwTownSite site = {5000, 44, 0};
	for (int x = 4940; x <= 5060; x++)
		for (int y = 0; y < 80; y++) OwStoreSet(&s, x, y, kOwAir);
	Draw(&s, 4960, 40, "#######/#..i..#/D.....#/DB...B#/#######");
	Draw(&s, 5010, 40, "#######/#.....#/D.....#/DB....#/#######");
	Draw(&s, 5030, 40, "### ###/#..i..#/D.....#/DB....#/#######");
	Draw(&s, 5049, 40, "B");  // Out of the claim.
	OwTownBed beds[kTownBeds];
	CHECK(OwTownHouses(&s, seed, &site, beds) == 3);
	CHECK(beds[0].x == 4961 && beds[0].needs == kHouseGood && beds[1].needs == kHouseLight && beds[2].needs == kHouseRoof);
	OwStoreFree(&s);
}

TEST_MAIN(
	TestTowns();
)
