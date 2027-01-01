#include "test.h"
#include "ow_mode.h"
#include "ow_items.h"
#include "ow_craft.h"
#include "ow_trade.h"

OwState g_ow;

static void TestStory(void) {
	CHECK(!OwStoryGiveKey(-1, 1) && !OwStoryGiveKey(kOwPlayers, 1));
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
	// The gate comes after the keys, once, and changes none of them.
	CHECK(!OwStoryBossBeaten(kOwCastle) && OwStoryGiveKey(1, kOwCastle) && OwStoryBossBeaten(kOwCastle) && !OwStoryGiveKey(0, kOwCastle));
	CHECK(g_ow.story.beaten == 0x7f && g_ow.story.last_key == kOwCastle && OwStoryReward(kOwCastle) == 0x80 && !OwStoryReward(kOwLookout + kOwSides));
	OwStoryFind(kOwLookout);
	CHECK(g_ow.story.minis == kOwMiniLookout && !OwStoryBossBeaten(kOwLookout) && !OwStoryGiveKey(0, kOwLookout));
	g_ow.story.minis |= kOwMiniCaptain;
	CHECK(OwStoryBossBeaten(kOwLookout) && OwStoryReward(kOwLookout) == 0x4000 && !OwStoryBossBeaten(kOwHouse + 4));
	// Each side stronghold has bits of its own, and only what is beaten may have been paid out.
	for (int n = kOwLookout; n < kOwLookout + kOwSides; n++) {
		g_ow.story.minis = kOwMiniBigBoo;
		OwStoryFind(n);
		CHECK(!OwStoryBossBeaten(n) && OwStoryWon(1, true, false, g_ow.story.minis) == (1 | 1 << 7 | OwStoryReward(kOwHouse)));
		g_ow.story.minis |= OwStorySide(n, kOwMiniCaptain);
		CHECK(OwStoryReward(n) == 1u << (n - 1) && OwStoryWon(0, false, false, g_ow.story.minis) == (OwStoryReward(n) | OwStoryReward(kOwHouse)));
		for (int m = kOwHouse + 1; m < kOwLookout + kOwSides; m++) CHECK(OwStoryBossBeaten(m) == (m == n));
	}
	g_ow.story.minis = 0;
	// A ghost house has no key, and counts for nothing.
	OwStoryFind(kOwHouse + 1);
	CHECK(g_ow.story.minis == kOwMiniHouse << 1 && !OwStoryBossBeaten(kOwHouse + 1) && !OwStoryGiveKey(0, kOwHouse + 1) && OwStoryReward(kOwHouse + 2) == 0x800);
	g_ow.story.minis |= kOwMiniBigBoo << 1;
	CHECK(OwStoryBossBeaten(kOwHouse + 1) && !OwStoryBossBeaten(kOwHouse) && !OwStoryBossBeaten(kOwHouse + 2) && g_ow.story.beaten == 0x7f && g_ow.story.found == 0x7f);
}

static void TestKeySlots(void) {
	for (int id = 64; id <= 70; id++) {
		OwInv v = {0};
		OwChest chest = {0};
		uint32_t coins = 0;
		OwRecipe recipe = {.out = id, .out_count = 1};
		CHECK(OwItem(id)->kind == kKindKey && OwItem(id)->max_stack == 1);
		CHECK(!OwInvAdd(&v, id) && !OwPrice(id, true, 0));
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
