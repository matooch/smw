#include "test.h"
#include "ow_craft.h"
#include "ow_inv.h"
#include "ow_items.h"
#include <string.h>

// Feeds `n` frames of the same held bits.
static void Hold(OwInv *v, uint8_t lr, int n) { while (n--) OwInvInput(v, lr); }

TEST_MAIN(
	OwInv v; memset(&v, 0, sizeof(v));
	// Stacking: same item fills slot 0 up to 99, then the next empty hotbar slot; other items take the next empty slot.
	for (int i = 0; i < 99; i++) CHECK(OwInvAdd(&v, 2));
	CHECK(v.item[0] == 2 && v.count[0] == 99 && v.item[1] == 0);
	CHECK(OwInvAdd(&v, 2) && v.item[1] == 2 && v.count[1] == 1);
	CHECK(OwInvAdd(&v, 3) && v.item[2] == 3);
	// Selected slot take: empty -> false; last block clears the slot.
	v.selected = 5; CHECK(OwInvSelectedItem(&v) == 0 && !OwInvTakeSelected(&v));
	v.selected = 2; CHECK(OwInvSelectedItem(&v) == 3 && OwInvTakeSelected(&v) && v.item[2] == 0 && v.count[2] == 0);
	v.selected = 0; CHECK(OwInvTakeSelected(&v) && v.count[0] == 98);
	// Overflow: fill all 32 slots with 99, the next block is lost and nothing changes.
	for (int i = 0; i < kOwSlots; i++) { v.item[i] = 1; v.count[i] = 99; }
	CHECK(!OwInvAdd(&v, 1) && !OwInvAdd(&v, 2) && v.count[31] == 99);
	// Bag fill: hotbar full of other items, new item goes to the first bag slot; matching stack in the bag is used first.
	memset(&v, 0, sizeof(v));
	for (int i = 0; i < kOwHotbar; i++) { v.item[i] = 3; v.count[i] = 99; }
	v.item[9] = 2; v.count[9] = 5;
	CHECK(OwInvAdd(&v, 2) && v.count[9] == 6 && v.item[8] == 0);
	CHECK(OwInvAdd(&v, 1) && v.item[8] == 1);

	// Chord timing.
	memset(&v, 0, sizeof(v));
	Hold(&v, kOwBtnR, 3); CHECK(v.selected == 0);            // Held: nothing yet.
	Hold(&v, 0, 1); CHECK(v.selected == 1 && !v.open);       // Lone R moves right on release.
	Hold(&v, kOwBtnL, 1); Hold(&v, 0, 1); CHECK(v.selected == 0);
	Hold(&v, kOwBtnL, 1); Hold(&v, 0, 1); CHECK(v.selected == 7);  // Wraps.
	// L then R 3 frames later: chord, opens, releases move nothing.
	Hold(&v, kOwBtnL, 3); Hold(&v, kOwBtnL | kOwBtnR, 2);
	CHECK(v.open == 1);
	Hold(&v, kOwBtnR, 1); Hold(&v, 0, 1); CHECK(v.selected == 7 && v.open == 1);  // Chorded: the release moves nothing.
	// Both on the same frame: toggles closed.
	Hold(&v, kOwBtnL | kOwBtnR, 1); Hold(&v, 0, 1);
	CHECK(v.open == 0 && v.selected == 7);
	// Exactly 4 frames apart still counts; 5 does not.
	Hold(&v, kOwBtnL, 4); Hold(&v, kOwBtnL | kOwBtnR, 1); CHECK(v.open == 1);
	Hold(&v, 0, 1);
	Hold(&v, kOwBtnL, 5); Hold(&v, kOwBtnL | kOwBtnR, 1); CHECK(v.open == 1);  // Unchanged: too late.
	Hold(&v, kOwBtnR, 1); Hold(&v, 0, 1);                    // L then R released: the page flips twice, net zero.
	CHECK(v.selected == 7 && v.open == 1 && v.page == 0);
	// L released before R goes down is two lone presses, not a chord: each flips the page once (two, net zero).
	Hold(&v, kOwBtnL, 1); Hold(&v, 0, 1); Hold(&v, kOwBtnR, 1); Hold(&v, 0, 1);
	CHECK(v.open == 1 && v.selected == 7 && v.page == 0);

	// Inventory screen: cursor wraps over 8x4; cursor 32 is the equip cell (ticket 030).
	memset(&v, 0, sizeof(v));
	OwInvCursor(&v, -1, 0); CHECK(v.cursor == 7);
	OwInvCursor(&v, 1, 0); CHECK(v.cursor == 0);
	OwInvCursor(&v, 0, -1); CHECK(v.cursor == 24);
	OwInvCursor(&v, 1, 0); CHECK(v.cursor == 25);
	OwInvCursor(&v, 0, 1); CHECK(v.cursor == 32);  // Down from row 3 goes to the equip cell.
	OwInvCursor(&v, -1, 0); OwInvCursor(&v, 1, 0); CHECK(v.cursor == 32);  // Wrap through the armor slots.
	OwInvCursor(&v, 0, -1); CHECK(v.cursor == 24);  // Up from it goes to row 3 (column 0).
	OwInvCursor(&v, 0, 1); CHECK(v.cursor == 32);
	OwInvCursor(&v, 0, 1); CHECK(v.cursor == 0);    // Down from it wraps to row 0.
	// Pick up, drop in an empty slot, empty-on-empty does nothing.
	memset(&v, 0, sizeof(v)); v.item[0] = 2; v.count[0] = 99;
	OwInvPick(&v); CHECK(v.item[0] == 0 && v.hitem == 2 && v.hcount == 99);
	v.cursor = 11; OwInvPick(&v); CHECK(v.item[11] == 2 && v.count[11] == 99 && v.hcount == 0 && v.hitem == 0);
	v.cursor = 3; OwInvPick(&v); CHECK(v.item[3] == 0 && v.hcount == 0);
	// Swap with a different item; merge with the same item keeps the remainder held.
	v.item[3] = 3; v.count[3] = 4; v.cursor = 11; OwInvPick(&v); CHECK(v.hitem == 2 && v.hcount == 99 && v.item[11] == 0);
	v.cursor = 3; OwInvPick(&v); CHECK(v.item[3] == 2 && v.count[3] == 99 && v.hitem == 3 && v.hcount == 4);
	v.item[5] = 3; v.count[5] = 97; v.cursor = 5; OwInvPick(&v); CHECK(v.count[5] == 99 && v.hcount == 2 && v.hitem == 3);
	// Returning the held stack: merges into a matching slot, else the first empty one.
	OwInvReturnHeld(&v); CHECK(v.hcount == 0 && v.item[0] == 3 && v.count[0] == 2);

	// Ticket 029: power-up items and the equip slot.
	CHECK(OwItemPowerUp(kOwItemMushroom) == 1 && OwItemPowerUp(kOwItemCape) == 2 && OwItemPowerUp(kOwItemFlower) == 3);
	CHECK(!OwItemPowerUp(0) && !OwItemPowerUp(1) && !OwItemPowerUp(3) && !OwItemPowerUp(4) && !OwItemPowerUp(15) && !OwItemPowerUp(19) && !OwItemPowerUp(255));
	CHECK(OwItemIsBlock(1) && OwItemIsBlock(2) && OwItemIsBlock(kOwTileCount - 1));
	CHECK(!OwItemIsBlock(0) && OwItemIsBlock(4) && !OwItemIsBlock(kOwItemMushroom) && !OwItemIsBlock(255));
	memset(&v, 0, sizeof(v));  // Power-ups do not stack: each takes its own slot, count 1.
	CHECK(OwInvAdd(&v, kOwItemMushroom) && v.item[0] == kOwItemMushroom && v.count[0] == 1);
	CHECK(OwInvAdd(&v, kOwItemMushroom) && v.item[1] == kOwItemMushroom && v.count[1] == 1);
	CHECK(OwInvAdd(&v, kOwItemCape) && v.item[2] == kOwItemCape && v.count[2] == 1);
	CHECK(OwInvAdd(&v, kOwItemFlower) && v.item[3] == kOwItemFlower && v.count[3] == 1);
	v.equip = kOwItemFlower;
	CHECK(v.item[3] == kOwItemFlower && OwItemPowerUp(v.equip) == 3 && v.equip == 18);
	// Power-ups do not stack through the screen either: picking a power-up onto a held power-up swaps.
	memset(&v, 0, sizeof(v));
	OwInvAdd(&v, kOwItemMushroom);          // slot 0
	v.cursor = 0; OwInvPick(&v);            // held mushroom x1
	OwInvAdd(&v, kOwItemMushroom);          // slot 0 mushroom x1
	v.cursor = 0; OwInvPick(&v);            // swap, not merge
	CHECK(v.hcount == 1 && v.item[0] == kOwItemMushroom && v.count[0] == 1);

	// Ticket 030: the equip cell (cursor 32) in OwInvPick.
	memset(&v, 0, sizeof(v));
	v.cursor = 32; OwInvPick(&v);           // Nothing held, equip empty: nothing happens.
	CHECK(v.hcount == 0 && v.hitem == 0 && v.equip == 0);
	v.equip = kOwItemMushroom;
	OwInvPick(&v);                          // Nothing held, equip set: unequip into the hand.
	CHECK(v.hitem == kOwItemMushroom && v.hcount == 1 && v.equip == 0);
	OwInvPick(&v);                          // Holding a power-up, equip empty: equip it.
	CHECK(v.equip == kOwItemMushroom && v.hcount == 0 && v.hitem == 0);
	OwInvAdd(&v, kOwItemCape);              // slot 0: cape x1
	v.cursor = 0; OwInvPick(&v);            // held cape x1
	CHECK(v.hitem == kOwItemCape && v.hcount == 1);
	v.cursor = 32; OwInvPick(&v);           // Holding a power-up of count 1, equip set: swap.
	CHECK(v.hitem == kOwItemMushroom && v.hcount == 1 && v.equip == kOwItemCape);
	OwInvPick(&v);                          // And back again.
	CHECK(v.hitem == kOwItemCape && v.hcount == 1 && v.equip == kOwItemMushroom);
	// Holding anything else: nothing happens, on either side.
	memset(&v, 0, sizeof(v));
	v.item[0] = 2; v.count[0] = 5; v.cursor = 0; OwInvPick(&v);  // held dirt x5
	v.cursor = 32; v.equip = kOwItemFlower; OwInvPick(&v);
	CHECK(v.hitem == 2 && v.hcount == 5 && v.equip == kOwItemFlower && v.item[0] == 0);
	v.equip = 0; OwInvPick(&v);
	CHECK(v.hitem == 2 && v.hcount == 5 && v.equip == 0);

	// Ticket 039: the crafting page. A lone L / R release while open flips the page (the hotbar
	// selection stays put) and returns a held stack first; the recipe cursor wraps; Y crafts.
	memset(&v, 0, sizeof(v));
	v.item[0] = 3; v.count[0] = 8;  // 8 stone, 4 dirt: enough for the bench (recipe 0).
	v.item[1] = 2; v.count[1] = 4;
	Hold(&v, kOwBtnL, 2); Hold(&v, kOwBtnL | kOwBtnR, 1); Hold(&v, 0, 1);
	CHECK(v.open == 1 && v.page == 0 && v.selected == 0);
	Hold(&v, kOwBtnR, 2); Hold(&v, 0, 1);
	CHECK(v.page == 1 && v.selected == 0);  // A lone R release flipped the page, not the selection.
	v.cursor = 0; OwInvPick(&v);            // Hold the 8 stone ...
	CHECK(v.hitem == 3 && v.hcount == 8);
	Hold(&v, kOwBtnL, 1); Hold(&v, 0, 1);   // ... and a lone L release returns it before flipping back.
	CHECK(v.page == 0 && v.hcount == 0 && v.item[0] == 3 && v.count[0] == 8);
	Hold(&v, kOwBtnL, 1); Hold(&v, 0, 1);   // One more flip: back on crafting.
	CHECK(v.page == 1);
	for (int tier = 0; tier < 5; tier++) {
		OwInv armor = {0};
		CHECK(OwInvAdd(&armor, 76 + tier) && OwInvAdd(&armor, 81 + tier));
		OwInvPick(&armor);
		armor.cursor = 34;
		OwInvPick(&armor);
		CHECK(!armor.vest && armor.hcount);
		OwInvCursor(&armor, -1, 0);
		OwInvPick(&armor);
		CHECK(armor.helm == 76 + tier && !armor.hcount);
		armor.cursor = 1;
		OwInvPick(&armor);
		armor.cursor = 34;
		OwInvPick(&armor);
		CHECK(armor.vest == 81 + tier && OwArmor(&armor) == (tier == 4 ? 7 : tier + 2));
	}
	// Accessories: two worn, never two of a kind; other things stay in the hand.
	{
		OwInv w = {0};
		CHECK(OwInvWear(&w, kOwItemHeavyBoots) && w.acc[0] == kOwItemHeavyBoots && OwWears(&w, kOwItemHeavyBoots) && !w.item[0]);
		CHECK(OwInvWear(&w, kOwItemHeavyBoots) && !w.acc[1] && w.item[0] == kOwItemHeavyBoots);  // A second pair goes in the bag.
		w.cursor = 0; OwInvPick(&w);
		w.cursor = 36; OwInvPick(&w); CHECK(!w.acc[1] && w.hcount == 1);
		w.cursor = 34; OwInvPick(&w); CHECK(!w.vest && w.hcount == 1);
		w.cursor = 35; OwInvPick(&w); CHECK(w.acc[0] == kOwItemHeavyBoots && w.hcount == 1);
		OwInvReturnHeld(&w); OwInvPick(&w); CHECK(!w.acc[0] && !OwWears(&w, kOwItemHeavyBoots) && w.hitem == kOwItemHeavyBoots);
		w.cursor = 36; OwInvPick(&w); CHECK(w.acc[1] == kOwItemHeavyBoots && !w.hcount);
		OwInvCursor(&w, 1, 0); CHECK(w.cursor == 32);
	}
	// The recipe cursor wraps over the recipe count, both ways.
	OwInvRecipeMove(&v, 1); CHECK(v.rcursor == 1);
	v.rcursor = (uint8_t)kOwRecipeCount - 1;
	OwInvRecipeMove(&v, 1); CHECK(v.rcursor == 0);
	OwInvRecipeMove(&v, -1); CHECK(kOwRecipes[v.rcursor].out == 18);
	// Y crafts the recipe under the cursor: the bench needs 8 stone + 4 dirt and no station.
	for (v.rcursor = 0; kOwRecipes[v.rcursor].out != kOwBench;) v.rcursor++;
	OwInvCraftPick(&v, 0);
	CHECK(OwInvCount(&v, kOwBench) == 1 && OwInvCount(&v, 3) == 0 && OwInvCount(&v, 2) == 0);
	OwInvCraftPick(&v, 0);  // Nothing left: no craft, no change.
	CHECK(OwInvCount(&v, kOwBench) == 1);
	// The furnace needs a nearby bench.
	for (int i = 0; i < kOwSlots; i++) { v.item[i] = 0; v.count[i] = 0; }
	v.item[0] = 3; v.count[0] = 20;  // 20 stone: recipe 1 is the furnace, which needs a bench.
	v.rcursor = 0; OwInvStationMove(&v, 1); CHECK(kOwRecipes[v.rcursor].out == 25);
	OwInvCraftPick(&v, 0);
	CHECK(!OwInvCount(&v, 25));
	OwInvCraftPick(&v, 1 << kStationBench);
	CHECK(OwInvCount(&v, 25) == 1);

)
