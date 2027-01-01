// Open-world generated world for the game (ticket 102): generator v2 behind a chunk cache. Pure, integers only.
#include "ow_world.h"
#include "ow_landmark.h"
#include "ow_trove.h"
#include "ow_chasm.h"
#include "ow_well.h"
#include "ow_village.h"

#include <string.h>

// Enough for eight disjoint windows, their next shifts and nearby map
// pages. Chains use one-based indices so zero-initialization means empty.
// Only the game thread reads or writes this cache.
enum { kCacheN = 1024, kSurfaceRow = 16 };
typedef struct ChunkEntry {
	uint64_t seed;
	int cx, cy;
	unsigned next;
	uint8_t tiles[kOwChunk][kOwChunk];
} ChunkEntry;
static ChunkEntry g_cache[kCacheN], *g_last;
static unsigned g_bucket[kCacheN], g_next, g_generated;
unsigned OwGeneratedChunks(void) { return g_generated; }

static unsigned Bucket(int cx, int cy) {
	return ((unsigned)cx * 31 + (unsigned)cy * 127) % kCacheN;
}

static ChunkEntry *Lookup(uint64_t seed, int cx, int cy) {
	for (unsigned i = g_bucket[Bucket(cx, cy)]; i; i = g_cache[i - 1].next) {
		ChunkEntry *c = &g_cache[i - 1];
		if (c->cx == cx && c->cy == cy && c->seed == seed) return c;
	}
	return NULL;
}

static ChunkEntry *Reserve(uint64_t seed, int cx, int cy) {
	unsigned index = g_next++ % kCacheN;
	ChunkEntry *c = &g_cache[index];
	unsigned *link = &g_bucket[Bucket(c->cx, c->cy)];
	while (*link && *link != index + 1) link = &g_cache[*link - 1].next;
	if (*link) *link = c->next;
	unsigned b = Bucket(cx, cy);
	c->seed = seed, c->cx = cx, c->cy = cy, c->next = g_bucket[b];
	g_bucket[b] = index + 1;
	return c;
}

void OwCacheChunk(uint64_t seed, int cx, int cy, const uint8_t tiles[kOwChunk][kOwChunk]) {
	if (!Lookup(seed, cx, cy))
		memcpy(Reserve(seed, cx, cy)->tiles, tiles, kOwChunk * kOwChunk);
}

static const uint8_t *Chunk(uint64_t seed, int cx, int cy) {
	if (!g_last || g_last->seed != seed || g_last->cx != cx || g_last->cy != cy) {
		g_last = Lookup(seed, cx, cy);
		if (!g_last) {
			g_last = Reserve(seed, cx, cy);
			g_generated++;
			OwWorldChunk(seed, cx, cy, g_last->tiles);
		}
	}
	return &g_last->tiles[0][0];
}

int OwChunkCached(uint64_t seed, int cx, int cy) {
	return Lookup(seed, cx, cy) != NULL;
}

static OW_THREAD_LOCAL int g_rules;
int OwWorldRules(void) { return g_rules; }
void OwGeneratorSetRules(int rules) {
	g_rules = rules;
	OwOutpostForget();
	OwWellForget();
	OwChasmForget();
	OwLandmarkForget();
	OwTroveForget();
}

void OwWorldForget(void) {
	memset(g_bucket, 0, sizeof(g_bucket));
	g_last = NULL;
	g_next = 0;
	OwGeneratorSetRules(g_rules);
}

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
	// Copy each intersecting chunk once, including partial edges.
	for (int y = 0; y < kOwWindowH;) {
		int wy = y0 + y, ty = wy & 31, h = kOwChunk - ty;
		if (h > kOwWindowH - y) h = kOwWindowH - y;
		for (int x = 0; x < kOwWindowW;) {
			int wx = x0 + x, tx = wx & 31, w = kOwChunk - tx;
			if (w > kOwWindowW - x) w = kOwWindowW - x;
			const uint8_t *src = (unsigned)wy < kOwWorldRows ? Chunk(seed, wx >> 5, wy >> 5) : NULL;
			for (int r = 0; r < h; r++) {
				if (src) memcpy(&out[y + r][x], src + (ty + r) * kOwChunk + tx, w);
				else memset(&out[y + r][x], wy < 0 ? kMatAir : kMatBedrock, w);
			}
			x += w;
		}
		y += h;
	}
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
