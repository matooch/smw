#include "test.h"
#include "ow_hp.h"
#include <string.h>

static void Breath(void) {
	// Ticket 266: breath lasts 20 seconds, 40 with the mask, then it hurts once a second. Air gives all of it back.
	for (int mask = 0; mask < 2; mask++) {
		uint16_t breath = 0;
		int limit = mask ? kBreathMask : kBreath, hurt = 0;
		for (int i = 1; i < limit; i++) CHECK(!OwBreathStep(&breath, true, mask));
		for (int i = 0; i <= 180; i++) hurt += OwBreathStep(&breath, true, mask);
		CHECK(hurt == 4);
		CHECK(!OwBreathStep(&breath, false, mask) && !breath);
	}
}

TEST_MAIN(
	OwHp h; memset(&h, 0, sizeof(h));
	// Ticket 216: a new player gets 5 hearts, one with 10 keeps them.
	OwHpFill(&h);
	CHECK(h.hp == 10 && h.max == 10 && h.armor == 0);
	h.max = kOwMaxHp;
	OwHpFill(&h);
	CHECK(h.hp == 20 && h.max == 20);
	// 20 hp takes exactly 5 hits of 4; only the fifth returns true.
	for (int i = 1; i <= 4; i++) {
		CHECK(!OwHpDamage(&h, kOwHitDamage));
		CHECK(h.hp == (uint8_t)(kOwMaxHp - i * kOwHitDamage));
	}
	CHECK(OwHpDamage(&h, kOwHitDamage) && h.hp == 0);
	// Damage on 0 hp stays 0 and returns true.
	CHECK(OwHpDamage(&h, kOwHitDamage) && h.hp == 0);
	// Armor 2: a 4-hit does 2.
	OwHpFill(&h); h.armor = 2;
	CHECK(!OwHpDamage(&h, 4) && h.hp == kOwMaxHp - 2);
	// Armor 9: a 4-hit still does 1.
	OwHpFill(&h); h.armor = 9;
	CHECK(!OwHpDamage(&h, 4) && h.hp == kOwMaxHp - 1);
	// Fill restores 20 and leaves armor alone.
	OwHpFill(&h);
	CHECK(h.hp == 20 && h.armor == 9);
	// Ticket 213: a long fall hurts. Below 192 px (12 tiles) nothing; from 192 on
	// 2, and 2 more for every further 64.
	// Ticket 217: life hearts, 5 up to 10.
	OwHp g = {0};
	for (int max = 12; max <= kOwMaxHp; max += 2) CHECK(OwHpGrow(&g) && g.max == max && g.hp == max);
	CHECK(!OwHpGrow(&g) && g.max == kOwMaxHp);
	CHECK(OwFallDamage(191) == 0);
	CHECK(OwFallDamage(192) == 2);
	CHECK(OwFallDamage(255) == 2);
	CHECK(OwFallDamage(256) == 4);
	CHECK(OwFallDamage(320) == 6);
	Breath();
)