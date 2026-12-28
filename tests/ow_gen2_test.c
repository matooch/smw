// Ticket 034/048/052/054 acceptance tests: determinism, seams, structure,
// ores, caves, biomes, material counts, the 048 target proportions (seeds 1-3)
// and generation speed. Ticket 054: the world is unbounded across, so the
// proportion checks run on 2048-column windows at x0 = 0, +900,000 and
// -900,000 (each within +-25% of the x = 0 values), the edge chunks
// (-31250, -1, 0, 1, 31249) are checked against their neighbours, and
// OwSurface2 must not be symmetric around x = 0. clock() is allowed here
// only (the speed check).
#include "test.h"
#include "ow_gen2.h"
#include "ow_noise.h"
#include "ow_rng.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Speed limit in ms. make test builds with -O1 (generous); the -O2 acceptance
// run passes -DSPEED_LIMIT_MS=2000 (the ticket's bound).
#ifndef SPEED_LIMIT_MS
#define SPEED_LIMIT_MS 8000
#endif

static const uint64_t kSeeds[3] = { 1, 2, 3 };

// Ticket 054: a deterministic stand-in for "random x" (no rand() allowed,
// WORKFLOW rule 7): splitmix-style mixing of the loop counter.
static int FastHash(int n)
{
	uint64_t z = (uint64_t)(uint32_t)n + 0x9E3779B97F4A7C15ULL;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
	z = z ^ (z >> 31);
	return (int32_t)z;
}

// Floor division by a positive divisor (mirrors ow_gen2.c; the test links no
// generator internals).
static int FloorDiv(int n, int d)
{
	int q = n / d;
	if ((n % d) && ((n < 0) != (d < 0)))
		q--;
	return q;
}

// Proportion checks run on a 2048-column window (ticket 054). The window is
// filled column by column (tiles below the surface, above the floor).
#define SAMPLE_W 2048
#define IN_BIOME 255  // Sample tile inside an underground biome.

// Material tallies for one 2048-column window: counts of the tiles that the
// proportion checks use, plus per-column data for the shape checks.
typedef struct Sample {
	int surf[SAMPLE_W];              // Surface row per column.
	uint8_t tiles[kOwWorld2H][SAMPLE_W];  // Material id per tile (window only).
	int64_t counts[kMatCount];       // Material tile counts.
	int64_t airUnder;                // Cave air below the surface.
	int64_t bandStone[5];            // Stone per ore depth band.
	int64_t oreSeen[5];              // Ore tiles inside its own band.
	int64_t oreOutside;              // Ore tiles outside any band.
	int64_t under;                   // Non-air tiles below the surface.
} Sample;

// Ore depth ranges, mirrored from the generator for the range checks.
static const int kOreY0[5] = { 130, 180, 250, 330, 420 };
static const int kOreY1[5] = { 250, 350, 450, 500, 500 };
static const char *kOreNames[5] = { "copper", "iron", "silver", "gold", "gem" };
// 048 ore targets: share of band stone, in percent x 100 (150 = 1.5%).
static const int kOrePctLo[5] = { 150, 100,  50,  30,   5 };
static const int kOrePctHi[5] = { 300, 200, 120,  80,  20 };

// Noodle tunnel parameters, mirrored from the generator (052): seed offset,
// noise scale and the |noise| threshold that carves a tunnel. One large-scale
// gradient noise: at 24-40 scale no 1-3% configuration is 4-connected (the
// ticket's two-noise AND suggestion fragments further; see report 052).
#define NOODLE_SEED_OFF 0x243F6A88u
#define NOODLE_SCALE    144
#define NOODLE_TH       600

// Shaft parameters, mirrored from the generator (052).
#define SHAFT_SEED_OFF 0x13198A2Eu
#define SHAFT_LEN      96
#define SHAFT_WIDTH    2
#define SHAFT_SPREAD   6
#define BAND_COLS      1024

// 048 patch materials and names (gravel, clay, mud, ice).
static const int kPatchMats[4] = { kMatGravel, kMatClay, kMatMud, kMatIce };
static const char *kPatchNames[4] = { "gravel", "clay", "mud", "ice" };

// FNV-1a over a byte buffer (the ticket's grid hash).
static uint32_t FnvBuf(const uint8_t *b, int n)
{
	uint32_t h = 2166136261u;
	for (int i = 0; i < n; i++) {
		h ^= b[i];
		h *= 16777619u;
	}
	return h;
}

// Golden FNV-1a over 200 chunks (cx = 16 + i % 64, cy = 5 + i / 64) of seed 1:
// the underground band (rows 160..223) near x = 0, so the golden hash covers
// terrain -- surface, caves, patches and copper -- not just sky.
// Ticket 054 updates this hash on purpose (walls removed, floor-divided shaft
// bands and ore cells); ticket 055 updates it again on purpose (the biome map
// replaces the old bands: new surface families and amplitudes, blended
// transitions, balanced desert/snow variants, and the ore vein's surface gate
// now spans the vein). Pasted from the first passing run; any further
// generator change breaks it on purpose.
// Ticket 110 adds the fifth surface family and its grassland climate.
// Ticket 144 shapes the underground biomes and makes desert and snow whole plains regions.
// Ticket 155 extends coal generation through row 250.
static const uint32_t kChunkGolden = 0xb70d41b7u;

// Generate one 2048-column x 512-row sample window starting at column x0:
// every tile of every chunk that overlaps the window, then tallied. Columns
// outside the window are generated (chunk overhang) but not counted.
static void FillSample(uint64_t seed, int x0, Sample *s)
{
	static uint8_t ch[kOwChunk][kOwChunk];
	memset(s, 0, sizeof(*s));
	int cxFirst = FloorDiv(x0, kOwChunk);
	int cxLast = FloorDiv(x0 + SAMPLE_W - 1, kOwChunk);
	for (int cx = cxFirst; cx <= cxLast; cx++)
		for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++)
			OwGenChunk(seed, cx, cy, ch);
	for (int col = 0; col < SAMPLE_W; col++) {
		int x = x0 + col;
		s->surf[col] = OwSurface2(seed, x);
	}
	for (int cx = cxFirst; cx <= cxLast; cx++) {
		for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++) {
			OwGenChunk(seed, cx, cy, ch);
			for (int row = 0; row < kOwChunk; row++) {
				int y = cy * kOwChunk + row;
				for (int col = 0; col < kOwChunk; col++) {
					int x = cx * kOwChunk + col;
					if (x < x0 || x >= x0 + SAMPLE_W)
						continue;  // Chunk overhang.
					int m = ch[row][col];
					int c = x - x0;
					// Ticket 144: these are the proportions of ordinary rock. The underground biomes have their own
					// shapes (tests/ow_pocket_test.c).
					int depth;
					if (m != kMatBedrock && OwDeepBiomeAt(seed, x, y, &depth) != kBiomeIdCount) {
						s->tiles[y][c] = IN_BIOME;
						s->counts[kMatNova] += m == kMatNova;  // Its rows are mostly the lava layer.
						continue;
					}
					s->tiles[y][c] = (uint8_t)m;
					s->counts[m]++;
					if (m == kMatCoal) CHECK(y >= 40 && y <= 250);
					if (m == kMatNova) CHECK(y >= 450 && y <= 507);
					if (m >= kMatCopper && m <= kMatGem) {
						int o = m - kMatCopper;
						if (y >= kOreY0[o] && y <= kOreY1[o])
							s->oreSeen[o]++;
						else
							s->oreOutside++;
					}
					if (y > s->surf[c]) {
						if (m == kMatAir)
							s->airUnder++;
						else {
							s->under++;
							if (m == kMatStone)
								for (int o = 0; o < 5; o++)
									if (y >= kOreY0[o] && y <= kOreY1[o])
										s->bandStone[o]++;
						}
					}
				}
			}
		}
	}
}

// Vertical run statistics for one material in a 2048-column window (blob size
// check: 048 wants patches at least ~6 tiles across, i.e. mean run >= 6).
static void MatRunStats(const Sample *s, int m, int64_t *runs, int64_t *runSum)
{
	*runs = 0;
	*runSum = 0;
	for (int col = 0; col < SAMPLE_W; col++) {
		int inRun = 0, len = 0;
		for (int y = 0; y < kOwWorld2H; y++) {
			if (s->tiles[y][col] == m) {
				if (!inRun) { inRun = 1; len = 1; } else len++;
			} else if (inRun) {
				(*runs)++; *runSum += len;
				inRun = 0;
			}
		}
		if (inRun) { (*runs)++; *runSum += len; }
	}
}

// --- Ticket 052 shape checks (on a 2048-column window, ticket 054) ----------

// 4-neighbour connected component of tiles equal to `m` starting at
// (sx, sy), counted inside the window. Scratch state is static
// (single-threaded test); returns the component size.
static uint8_t g_vis[kOwWorld2H][SAMPLE_W];
static int32_t g_q[kOwWorld2H * SAMPLE_W];
static int g_cut;  // The last component touches an underground biome, which cuts veins short.

static int ComponentSize(const Sample *s, int m, int sx, int sy)
{
	memset(g_vis, 0, sizeof(g_vis));
	int head = 0, tail = 0;
	g_q[tail++] = sy * SAMPLE_W + sx;
	g_vis[sy][sx] = 1;
	int size = 0;
	g_cut = 0;
	static const int dx[4] = { 1, -1, 0, 0 };
	static const int dy[4] = { 0, 0, 1, -1 };
	while (head < tail) {
		int p = g_q[head++];
		int x = p % SAMPLE_W, y = p / SAMPLE_W;
		size++;
		for (int d = 0; d < 4; d++) {
			int nx = x + dx[d], ny = y + dy[d];
			if (nx < 0 || nx >= SAMPLE_W || ny < 0 || ny >= kOwWorld2H) continue;
			if (g_vis[ny][nx]) continue;
			if (s->tiles[ny][nx] == IN_BIOME) g_cut = 1;
			if (s->tiles[ny][nx] != (uint8_t)m) continue;
			g_vis[ny][nx] = 1;
			g_q[tail++] = ny * SAMPLE_W + nx;
		}
	}
	return size;
}

// Ore veins (052 spec): every ore tile belongs to a connected group (4-
// neighbour) of 3-8 tiles of the same kind. Checks every group in the window.
// Veins crossing the window edge count as bad; with 2048 columns and veins of
// at most 8 tiles that only happens if veins really do cross chunks.
static void CheckOreVeins(uint64_t seed, const Sample *s, int x0)
{
	int64_t groups = 0, bad = 0, minSize = 999999, maxSize = 0, sum = 0;
	int64_t perOreGroups[5] = { 0 }, perOreBad[5] = { 0 };
	for (int y = 0; y < kOwWorld2H; y++) {
		for (int x = 0; x < SAMPLE_W; x++) {
			int m = s->tiles[y][x];
			if (m < kMatCopper || m > kMatGem) continue;
			if (g_vis[y][x]) continue;
			int sz = ComponentSize(s, m, x, y);
			if (g_cut) continue;
			int o = m - kMatCopper;
			groups++;
			perOreGroups[o]++;
			sum += sz;
			if (sz < (int64_t)minSize) minSize = sz;
			if (sz > (int64_t)maxSize) maxSize = sz;
			if (sz < 3 || sz > 8) {
				bad++;
				perOreBad[o]++;
			}
		}
	}
	printf("seed %llu x0 %d: ore vein groups %lld, sizes %lld..%lld mean %.1f, "
		"outside 3-8: %lld\n",
		(unsigned long long)seed, x0, (long long)groups, (long long)minSize,
		(long long)maxSize, groups ? (double)sum / (double)groups : 0.0,
		(long long)bad);
	CHECK(groups > 0);
	CHECK(bad == 0);
	for (int o = 0; o < 5; o++)
		CHECK(perOreGroups[o] > 0 && perOreBad[o] == 0);
}

// Noodle tunnel connectivity (052 spec): the largest connected air component
// of the noodle carving in a 256x128 underground crop has at least 200 tiles.
// The carving is recomputed here with the mirrored noise parameters, inside
// the window.
static uint8_t g_crop[kOwWorld2H][SAMPLE_W];

static void CheckNoodleConnect(uint64_t seed, int x0)
{
	static const int crops[3][2] = {
		{ 256, 200 }, { 768, 250 }, { 1280, 320 }
	};
	for (int c = 0; c < 3; c++) {
		int cx0 = crops[c][0], y0 = crops[c][1], w = 256, h = 128;
		int64_t total = 0;
		for (int y = y0; y < y0 + h; y++) {
			for (int x = cx0; x < cx0 + w; x++) {
				g_crop[y][x] = 0;
				int32_t n1 = OwGrad2(seed + NOODLE_SEED_OFF, x0 + x, y, NOODLE_SCALE);
				if (n1 < 0) n1 = -n1;
				if (n1 < NOODLE_TH) {
					g_crop[y][x] = 1;
					total++;
				}
			}
		}
		// Largest component inside the crop only (BFS clamped to the crop).
		memset(g_vis, 0, sizeof(g_vis));
		int best = 0;
		static const int dx[4] = { 1, -1, 0, 0 };
		static const int dy[4] = { 0, 0, 1, -1 };
		for (int y = y0; y < y0 + h; y++) {
			for (int x = cx0; x < cx0 + w; x++) {
				if (g_crop[y][x] != 1 || g_vis[y][x]) continue;
				int head = 0, tail = 0;
				g_q[tail++] = y * SAMPLE_W + x;
				g_vis[y][x] = 1;
				int size = 0;
				while (head < tail) {
					int p = g_q[head++];
					int px = p % SAMPLE_W, py = p / SAMPLE_W;
					size++;
					for (int d = 0; d < 4; d++) {
						int nx = px + dx[d], ny = py + dy[d];
						if (nx < cx0 || nx >= cx0 + w || ny < y0 || ny >= y0 + h) continue;
						if (g_vis[ny][nx] || g_crop[ny][nx] != 1) continue;
						g_vis[ny][nx] = 1;
						g_q[tail++] = ny * SAMPLE_W + nx;
					}
				}
				if (size > best) best = size;
			}
		}
		printf("seed %llu x0 %d: noodle crop %d,%d 256x128: %lld tiles, "
			"largest component %d (target >=200)\n",
			(unsigned long long)seed, x0, cx0, y0, (long long)total, best);
		CHECK(total > 0);
		CHECK(best >= 200);
	}
}

// Entrances (052 spec): in every 1024-column band inside the window, at least
// one surface column has air from the surface tile down at least 15 rows (the
// shaft). The window edges can cut a band in half; the band's shafts are
// seeded per band, so we check every band the window overlaps.
static void CheckEntrances(uint64_t seed, const Sample *s, int x0)
{
	int firstBand = FloorDiv(x0, BAND_COLS);
	int lastBand = FloorDiv(x0 + SAMPLE_W - 1, BAND_COLS);
	for (int band = firstBand; band <= lastBand; band++) {
		int found = 0;
		int bestDepth = 0;
		int bx0 = band * BAND_COLS < x0 ? band * BAND_COLS : x0;
		int bx1 = (band + 1) * BAND_COLS > x0 + SAMPLE_W ? x0 + SAMPLE_W
			: (band + 1) * BAND_COLS;
		for (int x = bx0; x < bx1; x++) {
			int c = x - x0;
			int top = s->surf[c];
			if (top < 1 || top >= kOwWorld2H) continue;
			if (s->tiles[top][c] != kMatAir) continue;  // Surface tile itself.
			int depth = 0;
			while (top + depth < kOwWorld2H - 4 && s->tiles[top + depth][c] == kMatAir)
				depth++;
			if (depth > bestDepth) bestDepth = depth;
			if (depth >= 15) {
				found = 1;
				break;
			}
		}
		printf("seed %llu: band %d entrance (x0 %d): deepest surface air run %d "
			"(target >=15, found %d)\n",
			(unsigned long long)seed, band, x0, bestDepth, found);
		CHECK(found);
	}
}

// All 048 target checks for one seed on one 2048-column window starting at
// x0. Underground = rows below the surface, above the bedrock floor; shares
// are of the non-air tiles unless the target says otherwise. The 054 walls
// are gone, so no columns are excluded. Prints measured vs target.
static void CheckSample(uint64_t seed, int x0, const Sample *s)
{
	const int *surf = s->surf;
	int64_t under = s->under;
	int64_t airUnder = s->airUnder;
	int64_t allUnder = under + airUnder;
	for (int o = 0; o < 5; o++) {
		printf("seed %llu x0 %d: %s count %lld\n",
			(unsigned long long)seed, x0, kOreNames[o], (long long)s->oreSeen[o]);
		CHECK(s->oreSeen[o] > 0);
	}
	CHECK(s->oreOutside == 0);
	CHECK(airUnder > 0);  // Caves: air below the surface exists.

	// Caves: air is 8-15% of the underground.
	printf("seed %llu x0 %d: cave air %lld / %lld = %.2f%% (target 8-15%%)\n",
		(unsigned long long)seed, x0, (long long)airUnder, (long long)allUnder,
		100.0 * (double)airUnder / (double)allUnder);
	CHECK(100 * airUnder >= 8 * allUnder && 100 * airUnder <= 15 * allUnder);

	// Stone at least 70% of the underground.
	printf("seed %llu x0 %d: stone %.2f%% (target >=70%%)\n",
		(unsigned long long)seed, x0, 100.0 * s->counts[kMatStone] / under);
	CHECK(100 * s->counts[kMatStone] >= 70 * under);

	// Gravel, clay, mud, ice: each 2-6%, in blobs >= ~6 tiles across
	// (mean vertical run >= 6). Only check materials present in a
	// reasonable amount (>= 1% of underground): a 2048-column sample may
	// not contain every biome's patches in full.
	for (int p = 0; p < 4; p++) {
		int64_t runs, runSum;
		MatRunStats(s, kPatchMats[p], &runs, &runSum);
		double pct = 100.0 * s->counts[kPatchMats[p]] / under;
		printf("seed %llu x0 %d: %s %.2f%% (target 2-6%%), mean run %.1f (target >=6)\n",
			(unsigned long long)seed, x0, kPatchNames[p], pct,
			runs ? (double)runSum / (double)runs : 0.0);
		if (pct >= 1.0) {
			if (kPatchMats[p] != kMatIce)  // Ice lies only under snow regions, so its share follows how much of them the window holds.
				CHECK(100 * s->counts[kPatchMats[p]] >= 2 * under);
			CHECK(100 * s->counts[kPatchMats[p]] <= 6 * under);
			CHECK(runSum >= 6 * runs);
		}
	}

	// Ores: share of band stone in the target range, strict count order
	// copper > iron > silver > gold > gem.
	for (int o = 0; o < 5; o++) {
		printf("seed %llu x0 %d: %s %.3f%% of band stone %lld (target %d.%02d-%d.%02d%%)\n",
			(unsigned long long)seed, x0, kOreNames[o],
			s->bandStone[o] ? 100.0 * s->oreSeen[o] / s->bandStone[o] : 0.0,
			(long long)s->bandStone[o],
			kOrePctLo[o] / 100, kOrePctLo[o] % 100, kOrePctHi[o] / 100, kOrePctHi[o] % 100);
		CHECK(10000 * s->oreSeen[o] >= kOrePctLo[o] * s->bandStone[o]);
		CHECK(10000 * s->oreSeen[o] <= kOrePctHi[o] * s->bandStone[o]);
	}
	CHECK(s->oreSeen[0] > s->oreSeen[1] && s->oreSeen[1] > s->oreSeen[2] &&
		s->oreSeen[2] > s->oreSeen[3] && s->oreSeen[3] > s->oreSeen[4]);

	// 052 shapes: ore veins, tunnel connectivity, surface entrances.
	CheckOreVeins(seed, s, x0);
	CheckNoodleConnect(seed, x0);
	CheckEntrances(seed, s, x0);

	// Noodle tunnels (052): tiles where the tunnel noise is inside its
	// threshold (below the cave-top band) are 1-3% of the underground, and
	// the deep air they carve is thin (vertical runs <= 3 for >= 25%).
	int64_t noodle = 0;
	int64_t deepAir = 0;
	int64_t deepAirThin = 0;
	for (int col = 0; col < SAMPLE_W; col++) {
		for (int y = 0; y < kOwWorld2H - 4; y++) {
			if (y <= surf[col] + 20 || s->tiles[y][col] == IN_BIOME) continue;
			int32_t n1 = OwGrad2(seed + NOODLE_SEED_OFF, x0 + col, y, NOODLE_SCALE);
			if (n1 < 0) n1 = -n1;
			if (n1 < NOODLE_TH) noodle++;
			if (s->tiles[y][col] == kMatAir) {
				deepAir++;
				int run = 1;
				for (int yy = y + 1; yy < kOwWorld2H - 4 && s->tiles[yy][col] == kMatAir; yy++)
					run++;
				if (run <= 3) deepAirThin++;
			}
		}
	}
	printf("seed %llu x0 %d: noodle tunnels %.2f%% of underground (target 1-3%%); "
		"thin deep air %.1f%% (target >=25%%)\n",
		(unsigned long long)seed, x0, 100.0 * noodle / allUnder,
		deepAir ? 100.0 * deepAirThin / deepAir : 0.0);
	CHECK(100 * noodle >= 1 * allUnder && 100 * noodle <= 3 * allUnder);
	CHECK(4 * deepAirThin >= deepAir);

	// No cavern within 20 rows of the surface: every air run in the
	// band is at most 2 columns wide, and entrance shafts (052) are
	// exempt: they are allowed to be wider where they wind. Shaft columns
	// are recomputed from the hashes for every band the window overlaps.
	int wideRuns = 0;
	int shaftCols[SAMPLE_W];
	memset(shaftCols, 0, sizeof(shaftCols));
	for (int band = FloorDiv(x0, BAND_COLS); band <= FloorDiv(x0 + SAMPLE_W - 1, BAND_COLS); band++) {
		int count = 1 + (int)(OwHash3(seed + SHAFT_SEED_OFF, band, 0) % 2u);
		for (int k = 0; k < count; k++) {
			int col = band * BAND_COLS +
				(int)(OwHash3(seed + SHAFT_SEED_OFF, band, 1 + k) % (uint32_t)BAND_COLS);
			int top = OwSurface2(seed, col);
			int32_t drift = (int32_t)(OwHash3(seed + SHAFT_SEED_OFF, band, 100 + k) % 9u) - 4;
			for (int dy = 0; dy < SHAFT_LEN && top + dy < kOwWorld2H; dy++) {
				int cx = col;
				if (dy > 16)
					cx = col + (int)((int64_t)drift * (dy - 16) / 32);
				if (cx - col > SHAFT_SPREAD) cx = col + SHAFT_SPREAD;
				if (col - cx > SHAFT_SPREAD) cx = col - SHAFT_SPREAD;
				int half = SHAFT_WIDTH / 2;
				for (int wcol = cx - half; wcol < cx - half + SHAFT_WIDTH; wcol++)
					if (wcol >= x0 && wcol < x0 + SAMPLE_W)
						shaftCols[wcol - x0] = 1;
			}
		}
	}
	for (int col = 0; col < SAMPLE_W; col++) {
		for (int y = surf[col] + 1; y <= surf[col] + 20 && y < kOwWorld2H - 4; y++) {
			if (s->tiles[y][col] != kMatAir) continue;
			if (shaftCols[col]) continue;  // Entrance shaft: exempt (052).
			int w = 1;
			for (int xx = col + 1; xx < SAMPLE_W && s->tiles[y][xx] == kMatAir; xx++) w++;
			for (int xx = col - 1; xx >= 0 && s->tiles[y][xx] == kMatAir; xx--) w++;
			if (w > 2) wideRuns++;
		}
	}
	printf("seed %llu x0 %d: near-surface air runs wider than 2: %d (target 0)\n",
		(unsigned long long)seed, x0, wideRuns);
	CHECK(wideRuns == 0);

	// Hills: the surface varies by >= 20 rows across the full world; a
	// 2048-column window may not span enough families, so check >= 10 here.
	// Plains flatter than the night garden when both are present (055: the
	// surface families replace the old biome bands; amplitudes plains 6 <
	// night 32, as 048's plains < snow).
	int sMin = 9999, sMax = -9999;
	int bMin[kSurfaceFamilyCount], bMax[kSurfaceFamilyCount];
	for (int bi = 0; bi < kSurfaceFamilyCount; bi++) { bMin[bi] = 9999; bMax[bi] = -9999; }
	for (int col = 0; col < SAMPLE_W; col++) {
		int x = x0 + col;
		if (surf[col] < sMin) sMin = surf[col];
		if (surf[col] > sMax) sMax = surf[col];
		int bi = OwSurfaceBiome(seed, x);
		if (surf[col] < bMin[bi]) bMin[bi] = surf[col];
		if (surf[col] > bMax[bi]) bMax[bi] = surf[col];
	}
	printf("seed %llu x0 %d: surface rows %d..%d (range %d, target >=10); "
		"plains range %d < night range %d\n",
		(unsigned long long)seed, x0, sMin, sMax, sMax - sMin,
		bMax[kSurfacePlains] - bMin[kSurfacePlains], bMax[kSurfaceNight] - bMin[kSurfaceNight]);
	CHECK(sMax - sMin >= 10);
	if (bMax[kSurfacePlains] > bMin[kSurfacePlains] && bMax[kSurfaceNight] > bMin[kSurfaceNight])
		CHECK(bMax[kSurfacePlains] - bMin[kSurfacePlains] < bMax[kSurfaceNight] - bMin[kSurfaceNight]);

	// Dirt: 3-6 rows under the surface everywhere; desert columns (055:
	// desert is a per-region material variant of plains, hashed like
	// ow_gen2.c's OwColumnVariant) get sand instead. Shafts carve air into
	// the band, so the first three rows must be the band material or air;
	// row surf+7 must never be dirt or sand (the band is at most 6).
	int badDirt = 0, badDesert = 0;
	int sandCols = 0;
	for (int col = 0; col < SAMPLE_W; col++) {
		int x = x0 + col;
		int want = OwColumnVariant(seed, x) == kVariantDesert ? kMatSand : kMatDirt;
		if (want == kMatSand) sandCols++;
		for (int k = 1; k <= 3; k++) {
			if (surf[col] + k >= kOwWorld2H) break;
			int m = s->tiles[surf[col] + k][col];
			if (m != want && m != kMatAir) {
				if (want == kMatSand) badDesert++; else badDirt++;
				break;
			}
		}
		if (surf[col] + 7 < kOwWorld2H &&
			(s->tiles[surf[col] + 7][col] == kMatDirt ||
			 s->tiles[surf[col] + 7][col] == kMatSand)) badDirt++;
	}
	printf("seed %llu x0 %d: columns missing the 3-row dirt band: %d; desert sand band: %d "
		"(target 0/0); sand columns: %d\n",
		(unsigned long long)seed, x0, badDirt, badDesert, sandCols);
	CHECK(badDirt == 0 && badDesert == 0);

	printf("seed %llu x0 %d: stone %lld dirt %lld air-underground %lld gravel %lld clay %lld mud %lld ice %lld\n",
		(unsigned long long)seed, x0, (long long)s->counts[kMatStone],
		(long long)s->counts[kMatDirt], (long long)airUnder,
		(long long)s->counts[kMatGravel], (long long)s->counts[kMatClay],
		(long long)s->counts[kMatMud], (long long)s->counts[kMatIce]);
	CHECK(s->counts[kMatNova] > 0);
	CHECK(s->counts[kMatCoal] > 0 && s->counts[kMatCoal] < s->counts[kMatStone] / 100);
	CHECK(s->counts[kMatStone] > 0 && s->counts[kMatDirt] > 0);
	// Surface families appear across the window (a 2048-column sample may
	// not contain every family -- regions are 300-900 columns; check at
	// least 2).
	int biomeSeen[kSurfaceFamilyCount];
	memset(biomeSeen, 0, sizeof(biomeSeen));
	for (int col = 0; col < SAMPLE_W; col++)
		biomeSeen[OwSurfaceBiome(seed, x0 + col)]++;
	int biomesSeen = 0;
	for (int bi = 0; bi < kSurfaceFamilyCount; bi++) {
		printf("seed %llu x0 %d: family %d columns %d\n",
			(unsigned long long)seed, x0, bi, biomeSeen[bi]);
		if (biomeSeen[bi] > 0) biomesSeen++;
	}
	CHECK(biomesSeen >= 2);
}

// OwBackRock (ticket 224), and generation unchanged by it.
static void CheckBackRock(void)
{
	static uint8_t a[kOwChunk][kOwChunk];
	uint32_t h = 2166136261u;
	for (int i = 0; i < 200; i++) {
		OwGenChunk(1 + i % 4, (i * 37 % 401) - 200, 2 + i % 14, a);
		h = (h ^ FnvBuf(&a[0][0], kOwChunk * kOwChunk)) * 16777619u;
	}
	printf("200 chunks hash %08x\n", h);
	CHECK(h == 0x388e45e7u);
	int rocks = 0, ores = 0;
	for (uint64_t seed = 1; seed <= 20; seed++) {
		for (int n = 0; n < 4; n++) {  // 4,096 cells a seed.
			int cx = FastHash((int)seed * 101 + n) % 2000, cy = 3 + (unsigned)FastHash((int)seed * 7 + n * 13) % 12;
			OwGenChunk(seed, cx, cy, a);
			for (int i = 0; i < kOwChunk * kOwChunk; i++) {
				int x = cx * kOwChunk + i % kOwChunk, y = cy * kOwChunk + i / kOwChunk, m = a[i / kOwChunk][i % kOwChunk], depth;
				if (y < OwSurface2(seed, x) || OwDeepBiomeAt(seed, x, y, &depth) != kBiomeIdCount) continue;
				int r = OwBackRock(seed, x, y);
				int rock = m == kMatDirt || m == kMatStone || m == kMatSand || m == kMatClay || m == kMatGravel ||
					m == kMatMud || m == kMatSnow || m == kMatIce;
				if (rock || m == kMatGrass) { rocks++; CHECK(r == (m == kMatGrass ? kMatDirt : m)); }
				if ((m >= kMatCopper && m <= kMatGem) || m == kMatCoal) {
					ores++;
					CHECK(r != m && r != kMatAir && r != kMatCoal);
				}
			}
		}
	}
	CHECK(rocks > 10000 && ores > 100);
}

// Edge chunk columns for the ticket 054 seam test (defined outside TEST_MAIN:
// brace initializers inside the macro body confuse the preprocessor).
static const int kEdgeCx[5] = { kOwGen2MinCx, -1, 0, 1, kOwGen2MaxCx };

TEST_MAIN(
	uint8_t a[kOwChunk][kOwChunk];
	uint8_t b[kOwChunk][kOwChunk];

	// --- Determinism: FNV-1a over 200 underground chunks of seed 1 is fixed.
	// Chunk columns are around x = 0 (the old world's origin); the hash is
	// updated by tickets 054 and 055 (see kChunkGolden). ---
	{
		uint32_t h = 2166136261u;
		for (int i = 0; i < 200; i++) {
			OwGenChunk(1, 16 + i % 64, 5 + i / 64, a);
			uint32_t ch = FnvBuf(&a[0][0], kOwChunk * kOwChunk);
			h ^= ch;
			h *= 16777619u;
		}
		printf("200-chunk hash seed=1: %08x\n", h);
		CHECK(h == kChunkGolden);
	}

	// --- Seams: every tile depends only on (seed, x, y), never on the chunk,
 	// so a tile read via two different chunk calls is identical. Regenerate a
 	// chunk after generating other chunks and compare byte for byte. ---
 	{
 		OwGenChunk(1, 10, 5, a);
 		for (int i = 0; i < 50; i++)  // Interleave other work.
 			OwGenChunk(1, 40 + i % 7, 2 + i % 5, b);
 		OwGenChunk(1, 10, 5, b);
 		CHECK(memcmp(a, b, sizeof(a)) == 0);
 		// Same again with a different interleaving order.
 		OwGenChunk(1, 3, 9, a);
 		OwGenChunk(1, 7, 11, b);
 		OwGenChunk(1, 3, 9, b);
 		CHECK(memcmp(a, b, sizeof(a)) == 0);
 	}

 	// --- Ticket 054 seams: chunks at the range edges (cx = -31250, -1, 0,
 	// 1, 31249) join their neighbours with no seam. Each chunk is
 	// regenerated after its neighbour and after unrelated chunks; every
 	// tile must be byte-identical (the tiles are pure functions of
 	// (seed, x, y), so any difference is a seam). ---
 	{
 		for (int e = 0; e < 5; e++) {
 			int cx = kEdgeCx[e];
 			for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++) {
 				OwGenChunk(1, cx, cy, a);
 				// Regenerate after its right neighbour.
 				OwGenChunk(1, cx + 1, cy, b);
 				OwGenChunk(1, cx, cy, b);
 				CHECK(memcmp(a, b, sizeof(a)) == 0);
 				// Regenerate after an unrelated chunk.
 				OwGenChunk(1, cx + 42, 11, a);
 				OwGenChunk(1, cx, cy, a);
 				CHECK(memcmp(b, a, sizeof(a)) == 0);
 			}
 		}
 	}

 	// --- Structure: bedrock floor, air above the surface (054: no walls). ---
 	{
 		static Sample s;
 		FillSample(1, 0, &s);
 		// Determinism: the same window generated in reverse chunk order is
 		// byte-identical (FillSample always uses forward order; instead
 		// regenerate and re-hash).
 		uint32_t h1 = FnvBuf(&s.tiles[0][0], kOwWorld2H * SAMPLE_W);
 		FillSample(1, 0, &s);
 		uint32_t h2 = FnvBuf(&s.tiles[0][0], kOwWorld2H * SAMPLE_W);
 		CHECK(h1 == h2);
 		for (int y = 0; y < kOwWorld2H; y++)
 			for (int k = 0; k < 4; k++)
 				CHECK(s.tiles[kOwWorld2H - 1 - k][1000 + k] == kMatBedrock);
 		for (int col = 0; col < SAMPLE_W; col++) {
 			int surf = s.surf[col];
 			CHECK(surf >= 80 && surf <= 160);  // Around row 120 (048 hills reach further).
 			for (int y = 0; y < surf; y++)
 				CHECK(s.tiles[y][col] == kMatAir);
 		}
 	}

 	// --- Per seed: the 048 target proportions on three windows (ticket
 	// 054): x0 = 0 (the original values), x0 = 900,000 and x0 = -900,000,
 	// each within +-25% of the x = 0 values. The cave% and stone% are the
 	// stable measures; patch and ore proportions vary by biome, so they are
 	// only checked at x0 = 0 (the full CheckSample run above). ---
 	{
 		static Sample s0;
 		static Sample sP;
 		static Sample sN;
 		for (int si = 0; si < 3; si++) {
 			FillSample(kSeeds[si], 0, &s0);
 			FillSample(kSeeds[si], 900000, &sP);
 			FillSample(kSeeds[si], -900000, &sN);
 			printf("--- seed %llu ---\n", (unsigned long long)kSeeds[si]);
 			CheckSample(kSeeds[si], 0, &s0);
 			// +-25% proportion checks at the far windows: cave% and stone%.
 			int64_t all0 = s0.under + s0.airUnder;
 			double cave0 = 100.0 * (double)s0.airUnder / (double)all0;
 			double stone0 = 100.0 * (double)s0.counts[kMatStone] / (double)s0.under;
 			for (int w = 0; w < 2; w++) {
 				const Sample *s = w ? &sP : &sN;
 				int x0 = w ? 900000 : -900000;
 				int64_t all = s->under + s->airUnder;
 				double cave = 100.0 * (double)s->airUnder / (double)all;
 				double stone = 100.0 * (double)s->counts[kMatStone] / (double)s->under;
 				printf("seed %llu x0 %d: cave %.2f%% (x0=0: %.2f%%), stone %.2f%% (x0=0: %.2f%%)\n",
 					(unsigned long long)kSeeds[si], x0, cave, cave0, stone, stone0);
 				CHECK(cave >= cave0 * 0.75 && cave <= cave0 * 1.25);
 				CHECK(stone >= stone0 * 0.75 && stone <= stone0 * 1.25);
 			}
 		}
 	}

 	// --- No symmetry (ticket 054): OwSurface2(seed, x) != OwSurface2(seed,
 	// -x) for at least 90% of 1,000 samples across the world. ---
 	{
 		int differ = 0;
 		int samples = 0;
 		for (int i = 0; i < 1000; i++) {
 			int x = 1 + FastHash(i * 2654435761u) % 1000000;
 			samples++;
 			if (OwSurface2(kSeeds[0], x) != OwSurface2(kSeeds[0], -x))
 				differ++;
 		}
 		printf("surface symmetry: %d / %d samples differ (target >= 90%%)\n", differ, samples);
 		CHECK(10 * differ >= 9 * samples);
 	}

 	// --- Speed: 1,000 chunks at random (deterministic hash) x across the
 	// whole range, under 1 s at -O2 (clock allowed in tests). ---
 	{
 		uint32_t h = 2166136261u;
 		clock_t t0 = clock();
 		for (int i = 0; i < 1000; i++) {
 			int cx = kOwGen2MinCx + (int)((uint64_t)FastHash(i) % (uint64_t)(kOwGen2MaxCx - kOwGen2MinCx + 1));
 			int cy = 5 + FastHash(i * 31 + 7) % (kOwWorld2H / kOwChunk - 5);
 			OwGenChunk(1, cx, cy, a);
 			h = (h ^ FnvBuf(&a[0][0], kOwChunk * kOwChunk)) * 16777619u;
 		}
 		double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
 		printf("1000 chunks at random x: %.3f s (hash %08x)\n", secs, h);
 		CHECK(secs < 1.0);
 	}

	CheckBackRock();
 )