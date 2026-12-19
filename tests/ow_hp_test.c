#include "test.h"
#include "ow_hp.h"
#include <string.h>

TEST_MAIN(
	OwHp h; memset(&h, 0, sizeof(h));
	// Fill: hp 20, armor untouched.
	OwHpFill(&h);
	CHECK(h.hp == kOwMaxHp && h.armor == 0);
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
)