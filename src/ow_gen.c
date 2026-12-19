#include "ow_world.h"
#include "ow_rng.h"

// Surface: value noise at knots every kOwSurfaceKnot columns, heights
// clamped to rows 12..20, linear integer interpolation between knots, so
// neighbouring columns differ by at most 1.
enum {
	kOwSurfaceKnot = 16,   // columns between random knots
	kOwSurfaceMin  = 12,   // shallowest surface row
	kOwSurfaceMax  = 20,   // deepest surface row
	kOwDirtDepth   = 3,    // dirt rows below the grass
	kOwFloorTop    = 25    // rows kOwFloorTop..26 are always stone (floor)
};

static int OwKnotHeight(uint64_t seed, int knot)
{
	uint32_t h = OwHash3(seed, knot, 0);
	return (int)(kOwSurfaceMin + h % (uint32_t)(kOwSurfaceMax - kOwSurfaceMin + 1));
}

int OwSurfaceRow(uint64_t seed, int x)
{
	int knot = x / kOwSurfaceKnot;
	int frac = x % kOwSurfaceKnot;
	int a = OwKnotHeight(seed, knot);
	int b = OwKnotHeight(seed, knot + 1);
	return a + (b - a) * frac / kOwSurfaceKnot;
}

// Columns x0..x0+w-1 of a world that is world_w columns wide (stone walls in its two edge columns on each side).
static void OwGenCols(uint64_t seed, int x0, int w, int world_w, uint8_t out[kOwWindowH][kOwWindowW])
{
	int y;
	int i;
	for (i = 0; i < w; ++i) {
		int x = x0 + i;
		int surface;
		for (y = 0; y < kOwWindowH; ++y) {
			out[y][i] = (uint8_t)kOwAir; // air above the surface (rule 7: zero-initialised)
		}
		if (x < 2 || x >= world_w - 2) {
			for (y = 0; y < kOwWindowH; ++y) {
				out[y][i] = (uint8_t)kOwStone;
			}
			continue;
		}
		surface = OwSurfaceRow(seed, x);
		for (y = surface; y < kOwWindowH; ++y) {
			if (y == surface) {
				out[y][i] = (uint8_t)kOwGrass;
			} else if (y <= surface + kOwDirtDepth && y < kOwFloorTop) {
				out[y][i] = (uint8_t)kOwDirt;
			} else {
				out[y][i] = (uint8_t)kOwStone;
			}
		}
	}
}

void OwGenColumns(uint64_t seed, int x0, int w, uint8_t out[kOwWindowH][kOwWindowW])
{
	OwGenCols(seed, x0, w, kOwWorldW, out);
}

// The phase 1 window: its own edge walls, so the old golden hashes hold.
void OwGenWindow(uint64_t seed, uint8_t out[kOwWindowH][kOwWindowW])
{
	OwGenCols(seed, 0, kOwWindowW, kOwWindowW, out);
}
