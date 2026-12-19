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
)
