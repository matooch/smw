#include "test.h"
#include "ow_craft.h"
#include "ow_items.h"
#include "ow_trade.h"
#include "ow_gen2.h"
#include <string.h>

// The recipe producing `out`, or 0 when the table has none.
static const OwRecipe *Recipe(uint8_t out) {
	for (int i = 0; i < kOwRecipeCount; i++)
		if (kOwRecipes[i].out == out)
			return &kOwRecipes[i];
	return 0;
}

#define BENCH_MASK ((uint8_t)(1 << kStationBench))
#define FURNACE_MASK ((uint8_t)(1 << kStationFurnace))

static uint8_t StationTile(int x, int y) {
	if (x == -10 && y == 0) return kMatVillageBench;
	if (x == 10 && y == 0) return kMatBench;
	if (x == 10 && y == 6) return kMatFurnace;
	return kMatAir;
}

static void HeartRecipe(void) {
	// Ticket 218: the life heart, up to seven.
	const OwRecipe *heart = Recipe(kOwItemLifeHeart);
	OwInv h = {.item = {32, 33, 91}, .count = {6, 6, 10}};
	CHECK(heart && OwCraft(&h, heart, 1 << kStationAnvil) && OwInvCount(&h, kOwItemLifeHeart) == 1);
	CHECK(!OwHeartLimit(&h, kOwItemLifeHeart, 10) && OwHeartLimit(&h, kOwItemLifeHeart, 12) && OwHeartLimit(&h, kOwItemLifeHeart, 14));
	OwInv none = {0};
	CHECK(!OwHeartLimit(&none, kOwItemLifeHeart, 12) && OwHeartLimit(&none, kOwItemLifeHeart, 14) && !OwHeartLimit(&none, kOwItemTorch, 20));
}

// Ticket 277: a power-up is made at its station, costs more than the seed it grows from would bring, and is no way to make coins.
static void PowerUpRecipes(void) {
	static const struct { uint8_t out, station, seed; } p[] = {
		{kOwItemMushroom, kStationBench, 123}, {kOwItemCape, kStationCharm, 0}, {kOwItemFlower, kStationCharm, 124}, {kOwItemIceFlower, kStationCharm, 125},
	};
	for (int i = 0; i < 4; i++) {
		const OwRecipe *r = Recipe(p[i].out);
		CHECK(r && r->station == p[i].station && r->out_count == 1);
		int cost = 0, gems = 0, sold = 0;
		for (int j = 0; r && j < 3 && r->in[j]; j++) {
			cost += r->in_count[j] * OwPrice(r->in[j], false, 0);
			sold += r->in_count[j] * OwPrice(r->in[j], true, 0);
			gems += r->in[j] == kMatGem;
		}
		CHECK(cost > OwPrice(p[i].out, true, 0) && cost > OwPrice(p[i].seed, true, 0));
		if (p[i].out != kOwItemMushroom) CHECK(gems == 1 && sold > OwPrice(p[i].out, true, 0));
	}
}

TEST_MAIN(
	PowerUpRecipes();
	CHECK(OwStationsNear(-4, 0, StationTile) == BENCH_MASK);
	CHECK(OwStationsNear(10, 0, StationTile) == (BENCH_MASK | FURNACE_MASK));
	CHECK(OwStationsNear(10, 7, StationTile) == FURNACE_MASK);
	CHECK(!OwStationsNear(4, 1, StationTile));
	HeartRecipe();
	CHECK(!OwStationsNear(0, 0, StationTile));
	OwInv v; OwInv saved;
	// Every recipe's ids exist in the registry.
	CHECK(kOwRecipeCount == 92);
	for (int i = 0; i < kOwRecipeCount; i++) {
		const OwRecipe *r = &kOwRecipes[i];
		int cost = 0;
		for (int j = 0; j < 3 && r->in[j]; j++) {
			int buy = OwPrice(r->in[j], false, false);
			CHECK(buy > 0);
			cost += buy * r->in_count[j];
		}
		CHECK(100 * r->out_count * OwPrice(r->out, true, false) <= 85 * cost);
		CHECK(r->out && OwItem(r->out)->kind != kKindNone);
		for (int j = 0; j < 3 && r->in[j]; j++)
			CHECK(OwItem(r->in[j])->kind != kKindNone);
	}

	memset(&v, 0, sizeof(v));
	OwInvAdd(&v, kMatCoal);
	CHECK(Recipe(kOwItemTorch) && !OwCraft(&v, Recipe(kOwItemTorch), 0));
	OwInvAdd(&v, kMatStalk);
	CHECK(OwCraft(&v, Recipe(kOwItemTorch), 0));
	CHECK(v.item[0] == kOwItemTorch && v.count[0] == 4 && !v.count[1]);
	CHECK(OwItemIsBlock(kOwItemTorch) && OwPassable(kOwTorch) && OwDigFrames(kOwTorch, 0) == 1);
	CHECK(OwTorchSupported(0, 0, 0, kOwStone));
	CHECK(OwTorchSupported(kOwDirt, 0, 0, 0));
	CHECK(OwTorchSupported(0, kOwBackWall, 0, 0));
	CHECK(!OwTorchSupported(kOwTorch, kOwPlant, kOwStone, kOwDoor));
	CHECK(!OwTorchSupported(0, 0, 0, 0));

	memset(&v, 0, sizeof(v));
	OwInvAdd(&v, kMatCoal);
	OwInvAdd(&v, 33);
	CHECK(Recipe(kOwItemBomb) && OwCraft(&v, Recipe(kOwItemBomb), BENCH_MASK));
	CHECK(v.item[0] == kOwItemBomb && v.count[0] == 3 && !v.count[1]);

	for (int id = kOwItemHammer; id <= kOwItemBoomerang; id++) {
		const OwRecipe *r = Recipe(id);
		CHECK(r && r->station == kStationAnvil);
		if (!r) continue;
		memset(&v, 0, sizeof(v));
		v.item[0] = id == kOwItemHammer ? 33 : 34;  // Iron, silver.
		v.count[0] = 1;
		CHECK(!OwCraft(&v, r, 1 << kStationAnvil));
		v.count[0] = 2;
		CHECK(!OwCraft(&v, r, FURNACE_MASK));
		CHECK(OwCraft(&v, r, 1 << kStationAnvil));
		CHECK(v.item[0] == id && v.count[0] == 1);
	}

	// Every recipe consumes its entire batch at the indicated station.
	for (int i = 0; i < kOwRecipeCount; i++) {
		const OwRecipe *r = &kOwRecipes[i];
		v = (OwInv){0};
		for (int j = 0; j < 3 && r->in[j]; j++)
			for (int k = 0; k < r->in_count[j]; k++) CHECK(OwInvAdd(&v, r->in[j]));
		if (r->station) CHECK(!OwCraft(&v, r, 0));
		CHECK(OwCraft(&v, r, 1 << r->station));
		CHECK(OwInvCount(&v, r->out) == r->out_count);
		for (int j = 0; j < 3 && r->in[j]; j++) CHECK(!OwInvCount(&v, r->in[j]));
	}

	// OwInvCount counts over all 32 slots, hotbar and bag together.
	memset(&v, 0, sizeof(v));
	v.item[0] = 3; v.count[0] = 5;
	v.item[20] = 3; v.count[20] = 3;
	CHECK(OwInvCount(&v, 3) == 8);
	CHECK(OwInvCount(&v, 2) == 0 && OwInvCount(&v, 0) == 0);

	const OwRecipe *bench = Recipe(24);
	const OwRecipe *furnace = Recipe(25);
	CHECK(bench && furnace);

	// Can / can't with missing inputs; a failed craft changes nothing.
	memset(&v, 0, sizeof(v));
	CHECK(!OwCanCraft(&v, bench, 0));  // No station needed, but no inputs.
	CHECK(!OwCraft(&v, bench, 0));
	v.item[0] = 3; v.count[0] = 8; v.item[1] = 2; v.count[1] = 3;
	CHECK(!OwCanCraft(&v, bench, 0));  // One dirt short.
	v.count[1] = 4; v.count[0] = 7;
	CHECK(!OwCanCraft(&v, bench, 0));  // One stone short.
	v.count[0] = 8;
	CHECK(OwCanCraft(&v, bench, 0));
	memcpy(&saved, &v, sizeof(v));
	CHECK(OwCraft(&v, bench, 0));
	CHECK(v.item[0] == 24 && v.count[0] == 1);  // Inputs gone exactly; the bench took the freed slot.
	CHECK(v.item[1] == 0 && v.count[1] == 0);

	// Station mask respected: the furnace needs the bench bit, a bar the furnace bit.
	memset(&v, 0, sizeof(v));
	v.item[0] = 3; v.count[0] = 20;
	CHECK(!OwCanCraft(&v, furnace, 0));
	CHECK(!OwCanCraft(&v, furnace, FURNACE_MASK));  // Wrong station.
	CHECK(OwCanCraft(&v, furnace, BENCH_MASK));
	CHECK(!OwCraft(&v, furnace, 0));
	CHECK(v.item[0] == 3 && v.count[0] == 20);     // No change on a failed craft.
	CHECK(OwCraft(&v, furnace, BENCH_MASK));
	CHECK(v.item[0] == 25 && v.count[0] == 1);

	const OwRecipe *cu_bar = Recipe(32);
	CHECK(cu_bar);
	memset(&v, 0, sizeof(v));
	v.item[0] = 10; v.count[0] = 3;
	CHECK(!OwCanCraft(&v, cu_bar, BENCH_MASK));
	CHECK(OwCanCraft(&v, cu_bar, FURNACE_MASK));
	CHECK(OwCraft(&v, cu_bar, (uint8_t)(BENCH_MASK | FURNACE_MASK)));
	CHECK(v.item[0] == 32 && v.count[0] == 1);

	// Inputs come out of the bag first, then the hotbar, last slots first.
	memset(&v, 0, sizeof(v));
	v.item[31] = 3; v.count[31] = 4;  // Bag, last slot: 4 of the 8 stone.
	v.item[7] = 3; v.count[7] = 4;    // Hotbar, last slot: the other 4.
	v.item[2] = 2; v.count[2] = 4;
	CHECK(OwCraft(&v, bench, 0));
	CHECK(v.item[31] == 0 && v.item[7] == 0 && v.item[2] == 0);
	CHECK(v.item[0] == 24 && v.count[0] == 1);  // First empty slot from the top.
	memset(&v, 0, sizeof(v));
	v.item[31] = 3; v.count[31] = 8; v.item[8] = 2; v.count[8] = 4;
	CHECK(OwCraft(&v, bench, 0));
	CHECK(v.item[31] == 0 && v.item[8] == 0 && v.item[0] == 24);

	// Full inventory: the output has no room, false and nothing changes (inputs kept).
	memset(&v, 0, sizeof(v));
	for (int i = 0; i < kOwSlots; i++) { v.item[i] = 15; v.count[i] = 99; }
	v.item[30] = 3; v.count[30] = 8;
	v.item[31] = 2; v.count[31] = 4;
	memcpy(&saved, &v, sizeof(v));
	CHECK(OwCanCraft(&v, bench, 0));  // The inputs are there...
	CHECK(!OwCraft(&v, bench, 0));    // ...but the bench has no room.
	CHECK(memcmp(&saved, &v, sizeof(v)) == 0);

	// Output room counts partial stacks: 2 bricks need 2 free, a 98/99 stack has 1.
	// With no empty slot left, only the brick stack's free space counts.
	const OwRecipe *brick = Recipe(26);
	CHECK(brick);
	memset(&v, 0, sizeof(v));
	for (int i = 2; i < kOwSlots; i++) { v.item[i] = 15; v.count[i] = 99; }  // No empty slots.
	v.item[0] = 6; v.count[0] = 2;    // 2 clay.
	v.item[1] = 26; v.count[1] = 98;  // 98/99 bricks: 1 free.
	CHECK(OwCanCraft(&v, brick, FURNACE_MASK));
	CHECK(!OwCraft(&v, brick, FURNACE_MASK));  // No room for 2 bricks, nothing changes.
	v.count[1] = 97;                     // 2 free now.
	CHECK(OwCraft(&v, brick, FURNACE_MASK));
	CHECK(v.item[0] == 0 && v.item[1] == 26 && v.count[1] == 99);

	// One empty slot fits all four torches, with neither input exhausted.
	for (int i = 0; i < kOwSlots; i++) { v.item[i] = 3; v.count[i] = 99; }
	v.item[0] = kMatCoal;
	v.item[1] = kMatStalk;
	v.item[2] = v.count[2] = 0;
	CHECK(OwCraft(&v, Recipe(kOwItemTorch), 0));
	CHECK(v.item[2] == kOwItemTorch && v.count[2] == 4);

	// Next-tier pick: the recipe consumes the previous pick.
	const OwRecipe *iron_pick = Recipe(49);
	CHECK(iron_pick);
	memset(&v, 0, sizeof(v));
	v.item[0] = 33; v.count[0] = 6;  // 6 iron bars, no copper pick.
	CHECK(!OwCanCraft(&v, iron_pick, 1 << kStationAnvil));
	v.item[1] = 48; v.count[1] = 1;
	CHECK(OwCanCraft(&v, iron_pick, 1 << kStationAnvil));
	CHECK(OwCraft(&v, iron_pick, 1 << kStationAnvil));
	CHECK(v.item[1] == 0 && v.count[1] == 0);   // The copper pick's slot is empty.
	CHECK(v.item[0] == 49 && v.count[0] == 1);  // The iron pick took the freed slot.

	// Mushroom: 4 caps + berries at the bench (power-ups do not stack).
	const OwRecipe *shroom = Recipe(16);
	CHECK(shroom);
	memset(&v, 0, sizeof(v));
	v.item[0] = 60; v.count[0] = 4; v.item[1] = 110; v.count[1] = 1;
	CHECK(!OwCanCraft(&v, shroom, 0));
	CHECK(OwCraft(&v, shroom, BENCH_MASK));
	CHECK(v.item[0] == 16 && v.count[0] == 1 && v.item[1] == 0);

)