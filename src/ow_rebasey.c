#include "ow_rebasey.h"
#include "ow_world.h"

int OwRebaseRows(int y0, int min_row, int max_row)
{
	int n;
	if (max_row >= kOwRebaseDown) {
		n = kOwWorldRows - kOwWindowH - y0;
		n = n < kOwRebaseRows ? n : kOwRebaseRows;
		n = n < min_row - 1 ? n : min_row - 1;
		if (n <= 0)
			return 0;
		if (min_row - n < kOwRebaseUp) {  // The top player would then ask for up: settle in one move (lowest player to row 17).
			int u = kOwRebaseDown - 1 - (max_row - n);
			n -= u > 0 ? u : 0;
		}
		return n;
	}
	if (min_row < kOwRebaseUp) {
		n = y0 < kOwRebaseRows ? y0 : kOwRebaseRows;
		n = n < kOwRebaseKeep - max_row ? n : kOwRebaseKeep - max_row;
		n = n < kOwRebaseDown - 1 - max_row ? n : kOwRebaseDown - 1 - max_row;
		return n > 0 ? -n : 0;
	}
	return 0;
}
