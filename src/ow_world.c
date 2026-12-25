// Open-world generated world for the game (ticket 102): generator v2 behind a chunk cache. Pure, integers only.
#include "ow_world.h"
#include "ow_chasm.h"
#include "ow_well.h"
#include "ow_village.h"

// The cache only speeds up OwWorldChunk (a pure function), so what it holds never changes an answer; slots are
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
	OwWorldChunk(seed, cx, cy, g_cache[i].t);
	return &g_cache[i].t[0][0];
}

int OwChunkCached(uint64_t seed, int cx, int cy) {
	for (int i = 0; i < kCacheN; i++)
		if (g_cache[i].used && g_cache[i].seed == seed && g_cache[i].cx == cx && g_cache[i].cy == cy)
			return 1;
	return 0;
}

void OwWorldForget(void) {
	for (int i = 0; i < kCacheN; i++)
		g_cache[i].used = 0;
	g_last = -1;
	OwOutpostForget();
	OwWellForget();
	OwChasmForget();
}

static int g_rules;
int OwWorldRules(void) { return g_rules; }
void OwWorldSetRules(int rules) {
	if (rules != g_rules)
		g_rules = rules, OwWorldForget();
}

uint8_t OwGenTile(uint64_t seed, int x, int y) {
	if (y < 0)
		return kMatAir;
	if (y >= kOwWorldRows)
		return kMatBedrock;
	return Chunk(seed, x >> 5, y >> 5)[(y & 31) * kOwChunk + (x & 31)];  // shortcut: >> floors negatives on every target we build for.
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

static bool CrownTile(int tile, int cap) {
	return tile == cap || (cap == kMatLeaf && tile == kMatLeafTop);
}

// Follow the original column through earlier cuts. A surviving segment still holds
// the crown. The longest underground post fits in a pocket, the widest walkway
// between two cellar walls fits in 26 columns.
void OwFellCrown(uint64_t seed, int x, int y, int trunk, uint8_t (*read_tile)(int, int),
                 void (*fell)(int, int, int, int), int player) {
	if ((trunk != kMatWood && trunk != kMatStalk) || OwGenTile(seed, x, y) != trunk) return;
	int top = y - 1;
	while (OwGenTile(seed, x, top) == trunk) {
		if (y - top >= kOwBiomePocketH) return;
		top--;
	}
	int cap = OwGenTile(seed, x, top);
	bool tree = trunk == kMatWood;
	if (tree ? cap != kMatLeaf : cap != kMatCap && cap != kMatLedge) return;
	for (int row = top; row >= top - (tree ? 2 : 0); row--) {
		int l = x, r = x;
		int limit = tree ? 3 : 25;
		while (x - l < limit && CrownTile(OwGenTile(seed, l - 1, row), cap)) l--;
		while (r - x < limit && CrownTile(OwGenTile(seed, r + 1, row), cap)) r++;
		// A walkway can have several posts. Check every original support before
		// removing anything, even when the tile immediately below it was mined.
		if (row == top) {
			for (int col = l; col <= r; col++) {
				for (int i = 1; OwGenTile(seed, col, top + i) == trunk; i++)
					if (i > kOwBiomePocketH || read_tile(col, top + i) == trunk) return;
			}
		}
		for (int col = l; col <= r; col++) {
			int tile = OwGenTile(seed, col, row);
			if (CrownTile(tile, cap) && read_tile(col, row) == tile) fell(player, col, row, tile);
		}
	}
}
