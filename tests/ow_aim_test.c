#include "test.h"
#include "ow_aim.h"
#include "ow_use.h"

TEST_MAIN(
	OwSearch search = {0};
	search.x = 24; search.feet = 32; search.right = true;
	OwConsider(&search, (OwUse){kUseChest, 1, 1, 1, 1});
	OwConsider(&search, (OwUse){kUseDoor, 3, 0, 1, 2});
	CHECK(search.best.kind == kUseDoor);
	OwConsider(&search, (OwUse){kUseWell, 2, 0, 1, 2});
	CHECK(search.best.kind == kUseWell);
	OwConsider(&search, (OwUse){kUseFort, 0, 0, 1, 2});
	CHECK(search.best.kind == kUseFort);
	search.pointer = true;
	search.best.kind = 0;
	OwConsider(&search, (OwUse){kUseChest, 1, 1, 1, 1});
	CHECK(!search.best.kind);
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
	CHECK(OwDigAllowed(0, 2, 1) && OwDigAllowed(0, 511, 25) && OwDigAllowed(1536, 509, 25));  
	CHECK(OwDigAllowed(0, 1, 5) && OwDigAllowed(0, 0, 5) && OwDigAllowed(1536, 510, 5) && OwDigAllowed(1536, 511, 5) && OwDigAllowed(-1000000, 0, 5));  // Ticket 107: no walls.
	CHECK(OwDigAllowed(512, 0, 5) && OwDigAllowed(512, 1, 5) && OwDigAllowed(512, 510, 5) && OwDigAllowed(512, 511, 5));  // Mid-world window edges are not walls.
	CHECK(!OwDigAllowed(512, -1, 5) && !OwDigAllowed(512, 512, 5));  // Outside the window.
	CHECK(OwDigAllowed(0, 20, 24) && !OwDigAllowed(0, 20, 26) && !OwDigAllowed(0, 20, 0) && !OwDigAllowed(0, 20, -1) && !OwDigAllowed(0, 20, 27));
	// Ticket 041: a place needs at least one of the four neighbours solid; mid-air (all four false) is refused.
	CHECK(OwHasSolidNeighbour(1, 0, 0, 0) && OwHasSolidNeighbour(0, 1, 0, 0) && OwHasSolidNeighbour(0, 0, 1, 0) &&
	      OwHasSolidNeighbour(0, 0, 0, 1));
	CHECK(OwHasSolidNeighbour(1, 1, 1, 1));
	CHECK(!OwHasSolidNeighbour(0, 0, 0, 0));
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
