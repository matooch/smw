// Open-world generated world for the game (ticket 102): generator v2 behind a chunk cache. Pure, integers only.
#include "ow_world.h"
#include "ow_gen2.h"

// The cache only speeds up OwGenChunk (a pure function), so what it holds never changes an answer; slots are
// replaced round-robin, a fixed order. 128 chunks hold a window (16 x 3) and the places around it.
enum { kCacheN = 128, kSurfaceRow = 16 };
static struct { uint64_t seed; int cx, cy; uint8_t used; uint8_t t[kOwChunk][kOwChunk]; } g_cache[kCacheN];
static int g_next, g_last = -1;

static const uint8_t *Chunk(uint64_t seed, int cx, int cy) {
	if (g_last >= 0 && g_cache[g_last].seed == seed && g_cache[g_last].cx == cx && g_cache[g_last].cy == cy)
		return &g_cache[g_last].t[0][0];
	for (int i = 0; i < kCacheN; i++)
		if (g_cache[i].used && g_cache[i].seed == seed && g_cache[i].cx == cx && g_cache[i].cy == cy)
			return &g_cache[g_last = i].t[0][0];
	int i = g_last = g_next;
	g_next = (g_next + 1) % kCacheN;
	g_cache[i].seed = seed, g_cache[i].cx = cx, g_cache[i].cy = cy, g_cache[i].used = 1;
	OwGenChunk(seed, cx, cy, g_cache[i].t);
	return &g_cache[i].t[0][0];
}

uint8_t OwGenTile(uint64_t seed, int x, int y) {
	if (y < 0)
		return kMatAir;
	if (y >= kOwWorldRows)
		return kMatBedrock;
	uint8_t t = Chunk(seed, x >> 5, y >> 5)[(y & 31) * kOwChunk + (x & 31)];  // shortcut: >> floors negatives on every target we build for.
	if (x < 2 || x >= kOwWorldW - 2)  // The world's side walls (the old bound; gen v2 itself has none).
		return t == kMatBedrock ? t : kMatStone;
	return t;
}

void OwGenWindowAt(uint64_t seed, int x0, int y0, uint8_t out[kOwWindowH][kOwWindowW]) {
	for (int x = 0; x < kOwWindowW; x++)
		for (int y = 0; y < kOwWindowH; y++)
			out[y][x] = OwGenTile(seed, x0 + x, y0 + y);
}

int OwStartY0(uint64_t seed, int col) {
	int y0 = OwSurface2(seed, col) - kSurfaceRow;
	return y0 < 0 ? 0 : y0 > kOwWorldRows - kOwWindowH ? kOwWorldRows - kOwWindowH : y0;
}
