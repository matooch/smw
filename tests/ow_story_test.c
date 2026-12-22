#include "test.h"
#include "ow_mode.h"
#include "ow_items.h"
#include "ow_craft.h"
#include "ow_trade.h"

OwState g_ow;

static void TestStory(void) {
	CHECK(!OwStoryGiveKey(-1, 1) && !OwStoryGiveKey(4, 1));
	CHECK(!OwStoryGiveKey(0, 0) && !OwStoryGiveKey(0, 8));
	CHECK(!g_ow.story.found && !OwStoryCastleOpen());
	OwStoryFind(7);
	CHECK(g_ow.story.found == 0x40 && !OwStoryBossBeaten(7));
	for (int n = 1; n <= 7; n++) {
		CHECK(!OwStoryCastleOpen());
		CHECK(OwStoryGiveKey(n % 4, n));
		CHECK(!OwStoryGiveKey(0, n) && OwStoryBossBeaten(n));
		for (int p = 0; p < 4; p++) CHECK(OwStoryHasKey(p, n));
	}
	CHECK(OwStoryCastleOpen() && g_ow.story.found == 0x7f);
}

static void TestKeySlots(void) {
	for (int id = 64; id <= 70; id++) {
		OwInv v = {0};
		OwChest chest = {0};
		uint32_t coins = 0;
		OwRecipe recipe = {.out = id, .out_count = 1};
		CHECK(OwItem(id)->kind == kKindKey && OwItem(id)->max_stack == 1);
		CHECK(!OwInvAdd(&v, id) && !OwPrice(id, true, false));
		CHECK(!OwCraft(&v, &recipe, 0));
		// Even a stray key in the hotbar cannot be dropped or deposited.
		v.item[0] = id;
		v.count[0] = 1;
		CHECK(!OwInvTakeSelected(&v));
		OwInvPick(&v);
		CHECK(!v.hcount);
		OwInvRemove(&v, id, 1);
		OwChestMove(&chest, &v, &coins, 1, 0);
		CHECK(v.item[0] == id && v.count[0] == 1 && !chest.item[0]);
	}
}

TEST_MAIN(TestStory(); TestKeySlots();)
