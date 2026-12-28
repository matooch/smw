#include "test.h"
#include "ow_aim.h"
#include "ow_use.h"

// Ticket 211: a test world of 16x16 tiles. A cell blocks when g_blocks says so; outside, air.
static bool g_blocks[16][16];
static bool TBlocks(int tx, int ty) { return (unsigned)tx < 16 && (unsigned)ty < 16 && g_blocks[tx][ty]; }

#define SET(x, y, v) do { g_blocks[x][y] = (v); } while (0)
#define T2(a, b) do { a; b; } while (0)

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
	// Ticket 211: OwAimFirst, the selector's first block from its anchor. The anchor is (8, 8); the anchor tile and
	// the tile above it (the player's body) never block.
	for (int i = 0; i < 16 * 16; i++) SET(i / 16, i % 16, false);
	// A straight line checks the tile between: two blocks in a row, the near one first.
	T2(tx = 10, ty = 8);
	T2(SET(9, 8, true), SET(10, 8, true));
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 9 && ty == 8);
	// A gap then a block: the block is the first.
	T2(tx = 10, ty = 8);
	T2(SET(9, 8, false), SET(10, 8, true));
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 10 && ty == 8);
	// Down and left: the tile between, then the target.
	T2(tx = 8, ty = 10);
	T2(SET(8, 9, true), SET(8, 10, true));
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 8 && ty == 9);
	T2(SET(8, 9, false), SET(8, 10, false));
	T2(tx = 6, ty = 8);
	T2(SET(7, 8, true), SET(6, 8, true));
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 7 && ty == 8);
	T2(SET(7, 8, false), SET(6, 8, false));
	// Up: the tile between is the body tile and never blocks, so the block above is the first.
	T2(tx = 8, ty = 6);
	T2(SET(8, 7, true), SET(8, 6, true));
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 8 && ty == 6);
	// The anchor tile never blocks either: a block on it and on the body tile stays, the target is still the first.
	SET(8, 8, true);
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 8 && ty == 6);
	T2(SET(8, 8, false), T2(SET(8, 7, false), SET(8, 6, false)));
	// Diagonals, nothing blocked: the target itself.
	for (int sx = -1; sx <= 1; sx += 2)
		for (int sy = -1; sy <= 1; sy += 2) {
			T2(tx = 8 + sx * 2, ty = 8 + sy * 2);
			OwAimFirst(8, 8, &tx, &ty, TBlocks);
			CHECK(tx == 8 + sx * 2 && ty == 8 + sy * 2);
		}
	// One side tile of a diagonal step blocked: still open, the target itself.
	T2(tx = 10, ty = 10);
	SET(9, 8, true);  // The horizontal side of the first step; the vertical side (8, 9) is open.
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 10 && ty == 10);
	T2(SET(9, 8, false), SET(8, 9, true));
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 10 && ty == 10);
	// Both side tiles of a step blocked: the direction of the larger offset; on a tie, the horizontal.
	SET(9, 8, true);  // (8, 9) is still blocked from above.
	OwAimFirst(8, 8, &tx, &ty, TBlocks);  // Target (10, 10): a tie.
	CHECK(tx == 9 && ty == 8);
	T2(tx = 9, ty = 10);  // Offset 1, 2: the vertical offset is larger.
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 8 && ty == 9);
	T2(SET(9, 8, false), SET(8, 9, false));
	// A target that is air behind a wall: the wall is the first.
	T2(SET(9, 8, true), SET(10, 8, true));
	T2(tx = 10, ty = 8);
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 9 && ty == 8);
	// Beyond two: nothing moves.
	T2(tx = 11, ty = 8);
	SET(9, 8, false);
	OwAimFirst(8, 8, &tx, &ty, TBlocks);
	CHECK(tx == 11 && ty == 8);
	// OwAimHidden: a pointer on a solid block in reach hidden behind others; the first solid on the line, which the
	// line can meet off the pointer's row.
	int fx; int fy;
	const int px = 8 * 16 + 8; const int py = 8 * 16 + 24;  // The player's middle, anchor (8, 8).
	T2(SET(9, 8, true), SET(9, 9, true));
	SET(10, 8, true);
	CHECK(OwAimHidden(px, py, 10, 8, TBlocks, &fx, &fy));
	CHECK(fx == 9 && fy == 9);
	CHECK(!OwAimHidden(px, py, 9, 9, TBlocks, &fx, &fy));  // The near block itself: in sight.
	// A wall one tile thick leaves a way under it: the far block is in sight, not hidden.
	SET(9, 9, false);
	CHECK(!OwAimHidden(px, py, 10, 8, TBlocks, &fx, &fy));
	// Out of reach: nothing.
	fx = fy = 0;
	CHECK(!OwAimHidden(px, py, 13, 8, TBlocks, &fx, &fy));
	// Not a block: nothing.
	SET(10, 8, false);
	CHECK(!OwAimHidden(px, py, 10, 8, TBlocks, &fx, &fy));
)
