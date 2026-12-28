#include "test.h"
#include "ow_rebase.h"

TEST_MAIN(
	CHECK(OwRebaseDir(0, 385, 400) == 1 && OwRebaseDir(0, 384, 400) == 0);
	CHECK(OwRebaseDir(0, 400, 512) == 0);            // The rightmost is outside the window: spread too far.
	CHECK(OwRebaseDir(1536, 400, 450) == 1);         // Ticket 107: no last window.
	CHECK(OwRebaseDir(1000000 - 1000000 % 128, 400, 450) == 1 && OwRebaseDir(-1000000, 400, 450) == 1 && OwRebaseDir(-2000000, 10, 100) == -1);
	CHECK(OwRebaseDir(128, 10, 127) == -1 && OwRebaseDir(128, 10, 128) == 0);
	CHECK(OwRebaseDir(128, -1, 100) == 0);           // The leftmost is outside the window.
	CHECK(OwRebaseDir(0, 10, 100) == -1);            // Ticket 107: no first window; the world goes left past 0.
	CHECK(OwRebaseDir(128, 100, 300) == 0 && OwRebaseDir(128, 200, 300) == 0);
	// No ping-pong: after a shift right the same players are not told to go back.
	for (int lo = 385; lo < 512; lo++)
		CHECK(OwRebaseDir(256, lo - kOwRebaseCols, 511 - kOwRebaseCols) == 0);
)
