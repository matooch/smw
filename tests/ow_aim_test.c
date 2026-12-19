#include "test.h"
#include "ow_aim.h"

TEST_MAIN(
	int tx; int ty;
	// Small Mario standing on row 10 at column 16 (ypos = 10*16 - 32): front right, down, up.
	OwAimTarget(256, 128, 1, 0, 0, 0, &tx, &ty);
	CHECK(tx == 17 && ty == 9);
	OwAimTarget(256, 128, 0, 0, 0, 0, &tx, &ty);
	CHECK(tx == 15 && ty == 9);
	OwAimTarget(256, 128, 1, 0, 1, 0, &tx, &ty);
	CHECK(tx == 16 && ty == 10);
	OwAimTarget(256, 128, 1, 1, 1, 0, &tx, &ty);
	CHECK(tx == 16 && ty == 8);
	OwAimTarget(256, 128, 1, 1, 0, 1, &tx, &ty);
	CHECK(tx == 16 && ty == 7);
	CHECK(OwDigAllowed(2, 0) && OwDigAllowed(509, 24));
	CHECK(!OwDigAllowed(1, 5) && !OwDigAllowed(0, 5) && !OwDigAllowed(510, 5) && !OwDigAllowed(511, 5));
	CHECK(!OwDigAllowed(20, 25) && !OwDigAllowed(20, 26) && !OwDigAllowed(20, -1) && !OwDigAllowed(20, 27));
	CHECK(OwEditLatch(1, 1) == kOwEditDig && OwEditLatch(1, 0) == kOwEditPlace && OwEditLatch(0, 0) == kOwEditNone);
	// Small Mario at column 16, feet on row 10: occupies row 9 only, columns 16 only when aligned.
	CHECK(OwBodyOverlapsTile(256, 128, 0, 16, 9) && !OwBodyOverlapsTile(256, 128, 0, 16, 8));
	CHECK(!OwBodyOverlapsTile(256, 128, 0, 16, 10) && !OwBodyOverlapsTile(256, 128, 0, 17, 9));
	CHECK(OwBodyOverlapsTile(256, 128, 1, 16, 8) && !OwBodyOverlapsTile(256, 128, 1, 16, 7));
	CHECK(OwBodyOverlapsTile(263, 128, 0, 17, 9) && !OwBodyOverlapsTile(263, 128, 0, 15, 9));
	// SMW clip box x+2..x+13: Mario 4 px short of column 16 (xpos 240) does not overlap it; 243 is the first that does.
	CHECK(!OwBodyOverlapsTile(240, 128, 0, 16, 9) && !OwBodyOverlapsTile(242, 128, 0, 16, 9) && OwBodyOverlapsTile(243, 128, 0, 16, 9));
	CHECK(!OwBodyOverlapsTile(270, 128, 0, 15, 9) && OwBodyOverlapsTile(270, 128, 0, 17, 9));
	// Small Mario's head is at y+20 (row 8 is free above row 9); big Mario's is at y+6.
	CHECK(!OwBodyOverlapsTile(256, 128, 0, 16, 8) && OwBodyOverlapsTile(256, 128, 1, 16, 8));
	// Front aim: never inside the body, and the tile right next to the clip box (x+2..x+13), at every x.
	for (int x = 32; x < 1024; x++) {
		for (int r = 0; r < 2; r++) {
			OwAimTarget(x, 128, r, 0, 0, 1, &tx, &ty);
			CHECK(!OwBodyOverlapsTile(x, 128, 1, tx, ty));
			CHECK(r ? tx * 16 > x + 13 && tx * 16 <= x + 29 : tx * 16 + 15 < x + 2 && tx * 16 + 15 >= x - 14);
		}
	}
)
