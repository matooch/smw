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
		// The first tile fully past SMW's clip box (x+2..x+13), so a place in front never lands in Mario's body.
		*tx = facing_right ? ((xpos + 13) >> 4) + 1 : ((xpos + 2) >> 4) - 1;
		*ty = (ypos + 24) >> 4;
	}
}

bool OwDigAllowed(int x0, int tx, int ty) {
	return tx >= 0 && tx < kOwWindowW && ty >= 1 && ty < kOwWindowH - 1;  // Ticket 103: the whole table but its first and last row; the window follows the players.
}

bool OwHasSolidNeighbour(bool l, bool r, bool u, bool d) {
	return l || r || u || d;
}

void OwAimAnchor(int xpos, int ypos, int *cx, int *cy) {
	*cx = (xpos + 8) >> 4;
	*cy = (ypos + 24) >> 4;
}

static int StepClamp(int v) { return v < -kOwStepReach ? -kOwStepReach : v > kOwStepReach ? kOwStepReach : v; }

void OwAimStepped(int xpos, int ypos, int facing_right, int ahead, int down, int *tx, int *ty) {
	OwAimAnchor(xpos, ypos, tx, ty);
	int right = facing_right ? StepClamp(ahead) : -StepClamp(ahead);
	if (right > 0) *tx = ((xpos + 13) >> 4) + right;
	else if (right < 0) *tx = ((xpos + 2) >> 4) + right;
	*ty += StepClamp(down);
}

bool OwInReach(int dx, int dy) {
	return dx * dx + dy * dy <= kOwReach * (kOwReach + 1);
}

// Walk a straight line pixel by pixel to a point inside each side of the target. The first tile that blocks ends the
// line; getting into the target is seeing it.
bool OwAimVisible(int px, int py, int tx, int ty, bool (*blocks)(int tx, int ty)) {
	static const int8_t kPoints[4][2] = {{1, 8}, {14, 8}, {8, 1}, {8, 14}};
	for (int k = 0; k < 4; k++) {
		int dx = tx * 16 + kPoints[k][0] - px, dy = ty * 16 + kPoints[k][1] - py;
		int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
		for (int i = 0; i <= n; i++) {
			int x = (px + (n ? dx * i / n : 0)) >> 4, y = (py + (n ? dy * i / n : 0)) >> 4;
			if (x == tx && y == ty)
				return true;
			if (blocks(x, y))
				break;
		}
	}
	return false;
}

bool OwBodyOverlapsTile(int xpos, int ypos, int big, int tx, int ty) {
	// SMW's own Mario clip box (StandardSpriteToSpriteCollisionChecks_GetMarioClipping, smw_03.c:3414): x+2, 12 wide;
	// y+6 and 26 tall when big (standing), y+20 and 12 tall when small (tables at smw_03.c:272-273).
	int left = xpos + 2, right = xpos + 13, top = ypos + (big ? 6 : 20), bottom = ypos + 31;
	return left < tx * 16 + 16 && right >= tx * 16 && top < ty * 16 + 16 && bottom >= ty * 16;
}
