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
	*tx += facing_right ? StepClamp(ahead) : -StepClamp(ahead);
	*ty += StepClamp(down);
}

bool OwInReach(int dx, int dy) {
	return dx * dx + dy * dy <= kOwReach * (kOwReach + 1);
}

// Ticket 211: (x, y) is open on the walk: the anchor tile or the tile above it (the player's body) never block, or
// nothing blocks there.
static bool AimFree(int cx, int cy, int x, int y, bool (*blocks)(int tx, int ty)) {
	return (x == cx && y == cy) || (x == cx && y == cy - 1) || !blocks(x, y);
}

// Ticket 211: the first blocking tile from the anchor (cx, cy) towards (tx, ty), which is at most 2 columns and 2 rows
// away, or the target itself when nothing blocks on the way. The anchor tile and the tile above it (the player's body)
// never block. A straight line checks the tile between; a diagonal keeps going while one of the two side tiles of each
// step is open, and when both are blocked takes the direction the offset is larger, the horizontal one on a tie.
void OwAimFirst(int cx, int cy, int *tx, int *ty, bool (*blocks)(int tx, int ty)) {
	if (!(*tx >= cx - kOwStepReach && *tx <= cx + kOwStepReach && *ty >= cy - kOwStepReach && *ty <= cy + kOwStepReach))
		return;
	int x = cx, y = cy;
	for (int i = 0; i < 8; i++) {  // 8 steps, more than the 2 + 2 tiles the target is away: a safety net.
		if (x == *tx && y == *ty)
			break;  // The target is the first block.
		if (!AimFree(cx, cy, x, y, blocks))
			break;
		int dx = *tx - x, dy = *ty - y, sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
		int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
		if (dx && dy) {
			if (AimFree(cx, cy, x + sx, y, blocks) || AimFree(cx, cy, x, y + sy, blocks)) {  // A side tile of the step is open.
				x += sx, y += sy;
				continue;
			}
			if (ax >= ay)
				x += sx;  // The direction the offset is larger; the horizontal one on a tie.
			else
				y += sy;
		} else {
			x += sx, y += sy;
		}
	}
	*tx = x, *ty = y;
}

// The first solid tile on the straight line from pixel (px, py) to tile (tx, ty), through (*fx, *fy), or false when
// there is none: each of the four side points of the target is tried, a side point that reaches the target is seeing
// it, the first side point a tile blocks ends on that tile.
static bool AimFirstOn(int px, int py, int tx, int ty, bool (*blocks)(int tx, int ty), int *fx, int *fy) {
	static const int8_t kPoints[4][2] = {{1, 8}, {14, 8}, {8, 1}, {8, 14}};
	bool seen = false;
	for (int k = 0; k < 4; k++) {
		int dx = tx * 16 + kPoints[k][0] - px, dy = ty * 16 + kPoints[k][1] - py;
		int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
		for (int i = 0; i <= n; i++) {
			int x = (px + (n ? dx * i / n : 0)) >> 4, y = (py + (n ? dy * i / n : 0)) >> 4;
			if (x == tx && y == ty)
				return false;  // This side point sees the target.
			if (blocks(x, y)) {
				if (!seen)
					*fx = x, *fy = y;
				seen = true;
				break;  // This side point is blocked; try the next.
			}
		}
	}
	return seen;
}

// Walk a straight line pixel by pixel to a point inside each side of the target. The first tile that blocks ends the
// line; getting into the target is seeing it.
bool OwAimVisible(int px, int py, int tx, int ty, bool (*blocks)(int tx, int ty)) {
	int fx, fy;
	return !AimFirstOn(px, py, tx, ty, blocks, &fx, &fy);
}

// Ticket 211: a pointer on a solid block that is in reach but hidden behind others. True when the pointer's tile
// (tx, ty) is in reach and a solid block; (*fx, *fy) becomes the first solid block on the straight line from pixel
// (px, py) to the pointer's tile, or they stay -1 when the line finds none.
bool OwAimHidden(int px, int py, int tx, int ty, bool (*blocks)(int tx, int ty), int *fx, int *fy) {
	*fx = *fy = -1;
	if (!OwInReach(tx - (px >> 4), ty - (py >> 4)) || !blocks(tx, ty))
		return false;
	if (!AimFirstOn(px, py, tx, ty, blocks, fx, fy))
		return false;
	return true;
}

bool OwBodyOverlapsTile(int xpos, int ypos, int big, int tx, int ty) {
	// SMW's own Mario clip box (StandardSpriteToSpriteCollisionChecks_GetMarioClipping, smw_03.c:3414): x+2, 12 wide;
	// y+6 and 26 tall when big (standing), y+20 and 12 tall when small (tables at smw_03.c:272-273).
	int left = xpos + 2, right = xpos + 13, top = ypos + (big ? 6 : 20), bottom = ypos + 31;
	return left < tx * 16 + 16 && right >= tx * 16 && top < ty * 16 + 16 && bottom >= ty * 16;
}
