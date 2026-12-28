#include "test.h"
#include "ow_chest.h"
#include "ow_egg.h"
#include "ow_gen2.h"
#include "ow_world.h"
#include "ow_yoshi.h"

static int Eggs(uint64_t seed, int x, int y) {
	static OwChestTable t;
	t = (OwChestTable){0};
	OwChest *c = OwChestOpen(&t, seed, x, y);
	int n = 0;
	for (int i = 0; i < kChestSlots; i++) n += c->item[i] == kYoshiSpottedEgg ? c->count[i] : 0;
	return n;
}

static void Run(void) {
	for (uint64_t seed = 1; seed <= 300; seed++) {
		int x, y;
		CHECK(OwEggChest(seed, &x, &y));
		CHECK(x >= 16 - kEggNear && x <= 16 + kEggNear && y >= OwSurface2(seed, x) + 8);
		CHECK(OwGenTile(seed, x, y) == kMatChest);
		CHECK(OwGenTile(seed, x, y - 1) == kOwAir && !OwPassable(OwGenTile(seed, x, y + 1)));
		CHECK(Eggs(seed, x, y) == 1);
	}
	int deep = 0, high = 0;
	for (int x = 0; x < 2000; x++) deep += Eggs(5, x, 300), high += Eggs(5, x, 90);
	CHECK(deep > 150 && deep < 350 && !high);  // One in eight below ground.
}
TEST_MAIN(Run())
