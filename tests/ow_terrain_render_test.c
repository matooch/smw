#include "test.h"
#include "ow_terrain_render.h"
#include <stdlib.h>
#include <time.h>

// Spike 066: the extended terrain layer is a pure function of the cells. Runs from the repo root (assets/ow_terrain.dat).
static int g_mode;  // 0 flat dirt slab, 1 dirt over stone, 2 random dirt/stone
static int Cell(int tx, int ty) {
	if (ty < 0) return 0;
	if (ty >= 40 || tx < 0 || tx >= 64) return kOwTerrainOutOfRange;
	if (g_mode == 2) { unsigned h = (unsigned)tx * 2654435761u ^ (unsigned)ty * 40503u; h ^= h >> 13; return 2 + (int)(h & 1); }
	if (ty < 10) return 0;
	if (ty == 10) return 1;
	return g_mode == 1 && ty >= 14 ? 3 : 2;
}

static void Frame(uint16_t *out /* 256 * 224 */) {
	int x, y;
	for (y = 0; y < 224; ++y)
		for (x = 0; x < 256; x += 8) OwTerrainRenderRun(Cell, 160 + x, 160 + y, 8, out + y * 256 + x);
}

int main(void) {
	static uint16_t a[256 * 224], b[256 * 224];
	uint16_t air[16];
	int i, solid = 0, mixed = 0;

	CHECK(OwTerrainRenderReady());
	CHECK(OwTerrainRenderRun(Cell, 0, 0, 8, air) == 0);  // Sky.
	g_mode = 1;
	Frame(a); Frame(b);
	for (i = 0; i < 256 * 224; ++i) { CHECK(a[i] == b[i]); solid += (a[i] >> 15) & 1; }
	CHECK(solid > 256 * 224 / 2);
	/* Stone starts at world row 14*16 = 224 (frame row 64). Above the blend band the picture is the all-dirt one. */
	{
		int diff_above = 0, diff_below = 0;
		g_mode = 0; Frame(b);
		g_mode = 1; Frame(a);
		for (i = 0; i < 256 * 224; ++i) {
			int y = i / 256;
			if (a[i] != b[i]) { if (y < 64 - 8) ++diff_above; else ++diff_below; }
		}
		CHECK(diff_above == 0);
		CHECK(diff_below > 1000);
	}
	g_mode = 0;
	Frame(a);
	for (i = 0; i < 256 * 224; ++i) mixed += (a[i] >> 15) & 1;
	CHECK(mixed > 0);
	if (getenv("OW_BENCH")) {
		struct timespec t0, t1; int n = 200, k; double ms;
		g_mode = 2;  /* Worst case: every cell borders the other material. */
		clock_gettime(CLOCK_MONOTONIC, &t0);
		for (k = 0; k < n; ++k) Frame(a);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / n;
		printf("bench: full 256x224 screen, random dirt/stone cells: %.3f ms per frame\n", ms);
		g_mode = 0;
		clock_gettime(CLOCK_MONOTONIC, &t0);
		for (k = 0; k < n; ++k) Frame(a);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / n;
		printf("bench: full screen, uniform dirt (autotile only): %.3f ms per frame\n", ms);
	}
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
