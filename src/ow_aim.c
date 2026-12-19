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

bool OwDigAllowed(int x0, int tx, int ty) {
	return tx >= 0 && tx < kOwWindowW && x0 + tx >= 2 && x0 + tx < kOwWorldW - 2 && ty >= 0 && ty < 25;
}

int OwEditLatch(bool allowed, bool solid) {
	return !allowed ? kOwEditNone : solid ? kOwEditDig : kOwEditPlace;
}

bool OwBodyOverlapsTile(int xpos, int ypos, int big, int tx, int ty) {
	int top = ypos + (big ? 0 : 16), bottom = ypos + 31;
	return xpos < tx * 16 + 16 && xpos + 15 >= tx * 16 && top < ty * 16 + 16 && bottom >= ty * 16;
}
