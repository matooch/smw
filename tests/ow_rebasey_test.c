#include "test.h"
#include "ow_rebasey.h"
#include "ow_world.h"

// No ping-pong: from every state, apply the shift until it is 0. It settles, players stay in the table (rows 1..25 if
// they started there), and it never goes down after an up shift (a down shift may be followed by a small up shift).
static void Sweep(void) {
	for (int y0 = 0; y0 <= kOwWorldRows - kOwWindowH; y0 += 7)
		for (int lo = 0; lo <= 26; lo++)
			for (int hi = lo; hi <= 26; hi++) {
				int a = lo, b = hi, y = y0, ups = 0, steps = 0;
				for (int i = 0; i < 20; i++) {
					int n = OwRebaseRows(y, a, b);
					if (!n)
						break;
					CHECK(!(n > 0 && ups));
					CHECK(a - n >= (lo >= 1 ? 1 : lo) && b - n <= (hi <= 25 ? 25 : hi));
					CHECK(y + n >= 0 && y + n <= kOwWorldRows - kOwWindowH);
					CHECK(++steps <= 2);  // Settles within two moves.
					ups += n < 0;
					a -= n, b -= n, y += n;
				}
				CHECK(OwRebaseRows(y, a, b) == 0);
			}
}

TEST_MAIN(
	CHECK(OwRebaseRows(100, 17, 17) == 0 && OwRebaseRows(100, 18, 18) == 8);   // Down at row 18, by 8.
	CHECK(OwRebaseRows(100, 9, 9) == 0 && OwRebaseRows(100, 8, 8) == -8);      // Up above row 9, by 8.
	CHECK(OwRebaseRows(0, 2, 2) == 0);                                          // World top: no up.
	CHECK(OwRebaseRows(3, 2, 2) == -3);                                         // Up stops at world row 0.
	CHECK(OwRebaseRows(kOwWorldRows - kOwWindowH, 24, 24) == 0);                // World bottom: no down.
	CHECK(OwRebaseRows(kOwWorldRows - kOwWindowH - 5, 24, 24) == 5);
	CHECK(OwRebaseRows(100, 1, 20) == 0);                                       // Spread: a shift down would lose the top player.
	CHECK(OwRebaseRows(100, 5, 20) == 3);                                       // Partial: the top player stays in the table, the lowest ends on row 17.
	CHECK(OwRebaseRows(100, 12, 20) == 3);                                      // Cut so the lowest ends on row 17 and nobody asks for up.
	Sweep();
)
