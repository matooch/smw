#include "test.h"
#include "ow_items.h"
#include "ow_throw.h"
#include "ow_bomb.h"
#include "ow_inv.h"
#include "ow_world.h"
#include <string.h>

// Frozen pre-154 tool masks and timing rule. Cover empty hands and non-dig tools too.
static int LegacyFrames(int block, int selected) {
	const OwItemDef *b = OwItem(block), *item = OwItem(selected);
	int pick = item->tool.dig_kind == kDigPick ? item->tool_tier : 0;
	if (!b->hardness || item->tool.kind == kToolBomb)
		return -1;
	int missing = b->tool_tier > pick ? b->tool_tier - pick : 0;
	if (missing || item->tool.kind >= kToolMelee)
		return b->hardness * kOwHandRockSlow * (1 + missing);
	const uint64_t soft = 0x1f6;  // 1, 2, 4..8
	const uint64_t wood = (UINT64_C(1) << 24) | (UINT64_C(1) << kMatStalk) | (UINT64_C(1) << kMatCap) |
		(UINT64_C(1) << kMatPlank) | (UINT64_C(15) << kMatDoor);
	const uint64_t stone = 0x0f087ffe;  // 1..14, coal, 24..27
	uint64_t mask = item->tool.dig_kind == kDigPick ? stone : item->tool.dig_kind == kDigAxe ? wood :
		item->tool.dig_kind == kDigShovel ? soft : 0;
	bool rock = block == kMatStone || (block >= kMatCopper && block <= kMatGem) || block == kMatCoal;
	if (block >= 64 || !(mask >> block & 1)) return b->hardness * (rock ? kOwHandRockSlow : 1);
	int frames = b->hardness / (1 + (pick ? pick : 2 * item->tool_tier));
	int minimum = pick ? 2 : 1;
	return frames < minimum ? minimum : frames;
}

static void TestTools(void) {
	OwInv bombs = {0};
	for (int i = 0; i < 21; i++)
		CHECK(OwInvAdd(&bombs, kOwItemBomb));
	CHECK(bombs.count[0] == 20 && bombs.count[1] == 1);
	CHECK(OwDigFrames(kMatStone, kOwItemBomb) == -1);
	int cells = 0;
	for (int y = -3; y <= 3; y++)
		for (int x = -3; x <= 3; x++)
			cells += OwInBlast(16 * x, 16 * y);
	CHECK(cells == 13 && OwInBlast(32, 0) && !OwInBlast(32, 1) && OwInBlast(-16, -16));
	CHECK(OwBlastProtectedTile(kMatCastleStone));
	CHECK(OwDigFrames(kMatCastleStone, 51) == -1);
	CHECK(OwBlastProtectedTile(kMatBedrock) && !OwBlastProtectedTile(kMatStone));
	for (int t = kMatPlank; t <= kMatVillageBench; t++)
		CHECK(!OwBlastProtectedTile(t));
	CHECK(OwMineAs(kMatVillageBench) == kMatBench);
	for (int id = 40; id <= 51; id++) {
		const OwItemDef *item = OwItem(id);
		int tier = id % 4 + 1;
		CHECK(item->kind == kKindTool && item->max_stack == 1 && item->tool_tier == tier);
		CHECK(item->tool.kind == kToolDig && item->tool.reach && item->tool.swing_frames);
	}
	CHECK(OwDigFrames(kMatStalk, 44) == 4 && OwDigFrames(kMatCap, 44) == 2);
	// Ticket 210: every digging tool hits an enemy for 1 and reaches 16 pixels.
	for (int id = 0; id <= kOwItemIdMax; id++)
		if (OwItem(id)->tool.kind == kToolDig)
			CHECK(OwItem(id)->tool.damage == 1 && OwItem(id)->tool.reach == 16);
}

static void TestThrows(void) {
	const OwToolDef *hammer = &OwItem(kOwItemHammer)->tool;
	const OwToolDef *boom = &OwItem(kOwItemBoomerang)->tool;
	CHECK(hammer->kind == kToolThrow && hammer->damage == 2);
	CHECK(boom->kind == kToolThrow && boom->damage == 1);
	// Ticket 265: a stone flies 10 tiles level, either way, and is gone before the next one.
	for (int dir = -1; dir <= 1; dir += 2) {
		OwFlight s = {1000, 50, 0, dir, 0};
		int n = 1;
		while (!OwStoneStep(&s)) n++;
		CHECK(n < kSlingCooldown && s.y == 50 && (int32_t)(s.x - 1000) * dir >= 160 && (int32_t)(s.x - 1000) * dir < 168);
	}
	CHECK(OwItem(kOwItemSlingshot)->tool.kind == kToolThrow && OwItem(kOwItemFrostBomb)->tool.kind == kToolBomb && !OwItem(kOwItemFrostBomb)->tool.damage);
	CHECK(OwItem(kOwItemIceFlower)->power_up == 3 && OwItem(kOwItemReedMask)->kind == kKindAccessory && OwItem(kOwItemFrostCharm)->kind == kKindAccessory);
	CHECK(OwDigFrames(kOwDirt, kOwItemHammer) == 192 && OwDigFrames(kOwDirt, kOwItemBoomerang) == 192);
	for (int dir = -1; dir <= 1; dir += 2) {
		OwFlight h = {0, 100, 0, dir, 0}, b = h;
		for (int i = 1; i <= 24; i++) {
			OwHammerStep(&h);
			CHECK((int32_t)h.x == dir * 3 * i);
			CHECK(h.y == 64 + (i - 12) * (i - 12) / 4 + (i % 2));
			CHECK(!OwBoomerangStep(&b, 0, 100));
			CHECK(OwSwingDamage(boom, &b.hits, 3) == (i == 1));
		}
		CHECK((int32_t)b.x == dir * 96);
		for (int i = 1; i <= 17; i++) {
			CHECK(OwBoomerangStep(&b, -12 * dir, 124) == (i == 17));
			CHECK(OwSwingDamage(boom, &b.hits, 3) == (i == 1));
		}
		CHECK(b.y == 124);
	}
}

#include "assets/art/items.inc"

static void TestIcons(void) {
	for (int i = 0; i <= kOwItemIdMax; i++) {
		int visible = 0;
		for (int y = 0; y < 16; y++)
			for (int x = 0; x < 16; x++) {
				unsigned color = kItemIcons[i][y][x];
				CHECK(color < sizeof(kIconColors) / sizeof(*kIconColors));
				visible |= kIconColors[color] != 0;
			}
		CHECK(visible == (OwItem(i)->kind != kKindNone));
		if (visible)
			for (int j = 0; j < i; j++)
				CHECK(memcmp(kItemIcons[i], kItemIcons[j], sizeof(kItemIcons[i])) != 0);
	}
}

TEST_MAIN(
	TestIcons();
	TestThrows();
	TestTools();
	for (int block = 0; block <= 70; block++)
		for (int selected = 0; selected <= kOwItemIdMax; selected++)
			if (block != 23 && block != 31 && (block < 52 || block > 57))
				CHECK(OwDigFrames(block, selected) == LegacyFrames(block, selected == kOwItemBounceCap || selected == kOwItemCloudJar ? 0 : selected));  // It digs like a bare hand.
	for (int id = 4; id <= 9; id++) CHECK(OwItemIsBlock(id) && OwItem(id)->max_stack == 99);
	for (int tier = 1; tier <= 4; tier++) {
		int id = kOwItemCopperSword + tier - 1;
		const OwToolDef *sword = &OwItem(id)->tool;
		CHECK(sword->kind == kToolMelee && OwDigFrames(kOwDirt, id) == 192);  // Three seconds: a fight digs nothing.
		for (int swing = 0; swing < 2; swing++) {
			uint16_t hits = 0;
			CHECK(OwSwingDamage(sword, &hits, 11) == tier);
			CHECK(OwSwingDamage(sword, &hits, 0) == tier);
			for (int frame = 1; frame < sword->swing_frames; frame++)
				CHECK(OwSwingDamage(sword, &hits, 11) == 0);
		}
	}
	// Blocks 1-3: the original tile ids keep today's map16 numbers and icon colors.
	CHECK(OwItem(1)->kind == kKindBlock && OwItem(1)->map16 == 0x14A);
	CHECK(OwItem(2)->kind == kKindBlock && OwItem(2)->map16 == 0x14E);
	CHECK(OwItem(3)->kind == kKindBlock && OwItem(3)->map16 == 0x130);
	CHECK(OwItem(1)->body == 0xff5fb83c && OwItem(1)->edge == 0xff2f6a1a);
	CHECK(OwItem(2)->body == 0xff8a5a30 && OwItem(2)->edge == 0xff4a2d14);
	CHECK(OwItem(3)->body == 0xff8c8f96 && OwItem(3)->edge == 0xff4b4e55);
	// Dig hardness, frames with bare hands.
	CHECK(OwItem(1)->hardness == 8 && OwItem(2)->hardness == 8 && OwItem(3)->hardness == 20);
	CHECK(OwItem(4)->hardness == 6 && OwItem(5)->hardness == 10 && OwItem(6)->hardness == 10);
	CHECK(OwItem(7)->hardness == 8 && OwItem(8)->hardness == 6 && OwItem(9)->hardness == 14);
	CHECK(OwItem(10)->hardness == 30 && OwItem(11)->hardness == 40 && OwItem(12)->hardness == 50);
	CHECK(OwItem(13)->hardness == 60 && OwItem(14)->hardness == 80 && OwItem(15)->hardness == 0);
	// Materials 4-15: generator v2's OwMat numbers, stack 99; ores need the matching pick tier.
	for (int id = 10; id <= 15; id++)
		CHECK(OwItem(id)->kind == kKindMaterial && OwItem(id)->max_stack == 99);
	CHECK(OwItem(10)->tool_tier == 0 && OwItem(11)->tool_tier == 1 && OwItem(12)->tool_tier == 2);
	CHECK(OwItem(13)->tool_tier == 3 && OwItem(14)->tool_tier == 4 && OwItem(15)->tool_tier == 0);
	// Power-ups 16-18: SMW power-up numbers 1-3, they never stack.
	CHECK(OwItem(16)->kind == kKindPowerUp && OwItem(16)->power_up == 1 && OwItem(16)->max_stack == 1);
	CHECK(OwItem(17)->kind == kKindPowerUp && OwItem(17)->power_up == 2 && OwItem(17)->max_stack == 1);
	CHECK(OwItem(18)->kind == kKindPowerUp && OwItem(18)->power_up == 3 && OwItem(18)->max_stack == 1);
	// Crafted blocks 24-27: hardness 15, all have solid tiles.
	for (int id = 24; id <= 27; id++)
		CHECK(OwItem(id)->kind == kKindBlock && OwItem(id)->hardness == 15 && OwItemIsBlock(id));
	// Bars 32-35: materials, stack 99.
	for (int id = 32; id <= 35; id++)
		CHECK(OwItem(id)->kind == kKindMaterial && OwItem(id)->max_stack == 99);
	// Picks 48-51: tools, stack 1, tiers 1-4.
	CHECK(OwItem(48)->kind == kKindTool && OwItem(48)->tool_tier == 1 && OwItem(48)->max_stack == 1);
	CHECK(OwItem(49)->kind == kKindTool && OwItem(49)->tool_tier == 2 && OwItem(49)->max_stack == 1);
	CHECK(OwItem(50)->kind == kKindTool && OwItem(50)->tool_tier == 3 && OwItem(50)->max_stack == 1);
	CHECK(OwItem(51)->kind == kKindTool && OwItem(51)->tool_tier == 4 && OwItem(51)->max_stack == 1);
	// map16 round-trips for 1-3: each id owns its number and no other item shares it.
	for (int id = 1; id <= 3; id++) {
		uint16_t m = OwItem(id)->map16;
		int owners = 0;
		for (int other = 0; other <= kOwItemIdMax; other++)
			owners += OwItem(other)->map16 == m;
		CHECK(m && owners == 1);
	}
	// Unknown ids (the gaps, above the table, 0) are kKindNone rows, never NULL.
	CHECK(OwItem(0)->kind == kKindNone && OwItemIsBlock(kMatCoal) && OwDigFrames(23, 44) == 5);
	CHECK(OwDigFrames(31, 50) == 4320 && OwDigFrames(31, 51) == 18 && OwDigFrames(31, 75) == 15 && OwItem(kOwItemBomb)->max_stack == 20);
	CHECK(OwItemIsBlock(52) && OwItem(255)->kind == kKindNone);
	CHECK(OwItem(255) != NULL);
	// OwDigFrames (ticket 037): -1 when undiggable, otherwise hardness / (1 + pick tier), at least 2.
	CHECK(OwDigFrames(kOwDirt, 0) == 8);          // Dirt, bare hands.
	CHECK(OwDigFrames(kOwStone, 48) == 10);       // Stone (20) with a copper pick (tier 1).
	CHECK(OwDigFrames(kOwItemIronOre, 0) == 1920);  // Iron ore (tier 1), bare hands: 32 seconds.
	CHECK(OwDigFrames(kOwItemIronOre, 48) == 20);  // Iron ore (40) with a copper pick (tier 1).
	CHECK(OwDigFrames(kOwBedrock, 0) == -1);      // Bedrock: hardness 0.
	CHECK(OwDigFrames(kOwBedrock, 51) == -1);
	CHECK(OwDigFrames(kOwItemGem, 48) == 7680);   // Gem (tier 4) with a copper pick.
	CHECK(OwDigFrames(kOwItemGem, 51) == 16);     // Gem (80) with a gold pick (tier 4): 80 / 5.
	CHECK(OwDigFrames(kOwGrass, 0) == 8 && OwDigFrames(kOwStone, 0) == 480);
	CHECK(OwDigFrames(kOwStone, kOwItemWoodPick) == 20 && OwDigFrames(kOwStone, 44) == 480);  // The first pick; an axe is no help.
	CHECK(OwDigFrames(kMatCopper, kOwItemWoodPick) == 30 && OwDigFrames(kOwItemIronOre, kOwItemWoodPick) == 1920);
	CHECK(OwDigFrames(kOwItemMushroom, 0) == -1);  // Power-up: hardness 0, undiggable.
	CHECK(OwDigFrames(kOwBench, 0) == 15);
	CHECK(OwDigFrames(0, 0) == -1);               // Unknown block: kKindNone, hardness 0.
	CHECK(OwDigFrames(kOwDirt, 52) == 8);         // Unknown "tool": bare hands.
	// Every name fits the HUD font: <= 12 chars.
	for (int id = 0; id <= 255; id++) {
		const char *name = OwItem(id)->name;
		CHECK(name && strlen(name) <= 12);
	}
)