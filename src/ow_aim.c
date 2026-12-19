#include "ow_aim.h"
#include "ow_world.h"

void OwAimTarget(int xpos, int ypos, int facing_right, int up, int down, int big, int *tx, int *ty) {
	int col = (xpos + 8) >> 4;
	if (up) {
		*tx = col;
		*ty = (ypos + (big ? 0 : 16) - 1) >> 4;
	} else if (down) {
		*tx = col;
		*ty = (ypos + 32) >> 4;
	} else {
		*tx = col + (facing_right ? 1 : -1);
		*ty = (ypos + 24) >> 4;
	}
}

bool OwDigAllowed(int tx, int ty) {
	return tx >= 2 && tx < kOwWindowW - 2 && ty >= 0 && ty < 25;
}
