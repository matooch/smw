#include "ow_rebase.h"
#include "ow_world.h"

int OwRebaseDir(int x0, int min_col, int max_col) {
	if (min_col > kOwRebaseNear && max_col < kOwWindowW && x0 + kOwWindowW < kOwWorldW)
		return 1;
	if (max_col < kOwWindowW - kOwRebaseNear && min_col >= 0 && x0 > 0)
		return -1;
	return 0;
}
