// Ticket 034/048 acceptance tests: determinism, seams, structure, ores, caves,
// biomes, material counts, the 048 target proportions (seeds 1-3) and
// generation speed. clock() is allowed here only.
#include "test.h"
#include "ow_gen2.h"
#include "ow_noise.h"
#include "ow_rng.h"
#include <string.h>
#include <time.h>

// Speed limit in ms. make test builds with -O1 (generous); the -O2 acceptance
// run passes -DSPEED_LIMIT_MS=2000 (the ticket's bound).
#ifndef SPEED_LIMIT_MS
#define SPEED_LIMIT_MS 8000
#endif

static const uint64_t kSeeds[3] = { 1, 2, 3 };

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

// Golden FNV-1a over 200 chunks (cx = i % 128, cy = 5 + i / 128) of seed 1.
// The chunks sit in the underground band (rows 160..223), so the golden hash
// covers terrain -- surface, caves, patches and copper -- not just sky.
// Pasted from the first passing run; any generator change breaks it on purpose.
static const uint32_t kChunkGolden = 0xf9a4fa07u;

// Copy one generated chunk into the world (the chunk buffer is 32 bytes per
// row, the world 4096, so rows must be copied individually).
static void PutChunk(uint8_t world[kOwWorld2H][kOwWorld2W], int cx, int cy,
	const uint8_t ch[kOwChunk][kOwChunk])
{
	for (int row = 0; row < kOwChunk; row++)
		memcpy(&world[cy * kOwChunk + row][cx * kOwChunk], ch[row], kOwChunk);
}

static void FillWorld(uint64_t seed, uint8_t world[kOwWorld2H][kOwWorld2W])
{
	static uint8_t ch[kOwChunk][kOwChunk];
	for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++)
		for (int cx = 0; cx < kOwWorld2W / kOwChunk; cx++) {
			OwGenChunk(seed, cx, cy, ch);
			PutChunk(world, cx, cy, ch);
		}
}

// Same world, chunks generated in reverse order: the bytes must be identical
// (every tile depends only on seed/x/y, never on the chunk or call order).
static void FillWorldRev(uint64_t seed, uint8_t world[kOwWorld2H][kOwWorld2W])
{
	static uint8_t ch[kOwChunk][kOwChunk];
	for (int cy = kOwWorld2H / kOwChunk - 1; cy >= 0; cy--)
		for (int cx = kOwWorld2W / kOwChunk - 1; cx >= 0; cx--) {
			OwGenChunk(seed, cx, cy, ch);
			PutChunk(world, cx, cy, ch);
		}
}

// Vertical run statistics for one material (blob size check: 048 wants
// patches at least ~6 tiles across, i.e. mean run >= 6).
static void MatRunStats(const uint8_t world[kOwWorld2H][kOwWorld2W], int m,
	int64_t *tiles, int64_t *runs, int64_t *runSum)
{
	*tiles = 0; *runs = 0; *runSum = 0;
	for (int x = 0; x < kOwWorld2W; x++) {
		int inRun = 0, len = 0;
		for (int y = 0; y < kOwWorld2H; y++) {
			if (world[y][x] == m) {
				if (!inRun) { inRun = 1; len = 1; } else len++;
			} else if (inRun) {
				(*runs)++; *runSum += len; *tiles += len;
				inRun = 0;
			}
		}
		if (inRun) { (*runs)++; *runSum += len; *tiles += len; }
	}
}

// --- Ticket 052 shape checks ------------------------------------------------

// 4-neighbour connected component of tiles equal to `m` starting at (sx, sy),
// counted inside the whole world. Scratch state is static (single-threaded
// test); returns the component size.
static uint8_t g_vis[kOwWorld2H][kOwWorld2W];
static int32_t g_q[kOwWorld2H * kOwWorld2W];

static int ComponentSize(const uint8_t world[kOwWorld2H][kOwWorld2W], int m, int sx, int sy)
{
	memset(g_vis, 0, sizeof(g_vis));
	int head = 0, tail = 0;
	g_q[tail++] = sy * kOwWorld2W + sx;
	g_vis[sy][sx] = 1;
	int size = 0;
	static const int dx[4] = { 1, -1, 0, 0 };
	static const int dy[4] = { 0, 0, 1, -1 };
	while (head < tail) {
		int p = g_q[head++];
		int x = p % kOwWorld2W, y = p / kOwWorld2W;
		size++;
		for (int d = 0; d < 4; d++) {
			int nx = x + dx[d], ny = y + dy[d];
			if (nx < 0 || nx >= kOwWorld2W || ny < 0 || ny >= kOwWorld2H) continue;
			if (g_vis[ny][nx]) continue;
			if (world[ny][nx] != (uint8_t)m) continue;
			g_vis[ny][nx] = 1;
			g_q[tail++] = ny * kOwWorld2W + nx;
		}
	}
	return size;
}

// Ore veins (052 spec): every ore tile belongs to a connected group (4-
// neighbour) of 3-8 tiles of the same kind. Checks every group world-wide.
static void CheckOreVeins(uint64_t seed, const uint8_t world[kOwWorld2H][kOwWorld2W])
{
	int64_t groups = 0, bad = 0, minSize = 999999, maxSize = 0, sum = 0;
	int64_t perOreGroups[5] = { 0 }, perOreBad[5] = { 0 };
	for (int y = 0; y < kOwWorld2H; y++) {
		for (int x = 0; x < kOwWorld2W; x++) {
			int m = world[y][x];
			if (m < kMatCopper || m > kMatGem) continue;
			if (g_vis[y][x]) continue;
			int sz = ComponentSize(world, m, x, y);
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
	printf("seed %llu: ore vein groups %lld, sizes %lld..%lld mean %.1f, "
		"outside 3-8: %lld\n",
		(unsigned long long)seed, (long long)groups, (long long)minSize,
		(long long)maxSize, groups ? (double)sum / (double)groups : 0.0,
		(long long)bad);
	CHECK(groups > 0);
	CHECK(bad == 0);
	for (int o = 0; o < 5; o++)
		CHECK(perOreGroups[o] > 0 && perOreBad[o] == 0);
}

// Noodle tunnel connectivity (052 spec): the largest connected air component
// of the noodle carving in a 256x128 underground crop has at least 200 tiles.
// The carving is recomputed here with the mirrored noise parameters.
static uint8_t g_crop[kOwWorld2H][kOwWorld2W];

static void CheckNoodleConnect(uint64_t seed)
{
	static const int crops[3][3] = {
		{ 512, 200, 256 }, { 1536, 250, 256 }, { 3072, 320, 256 }
	};
	for (int c = 0; c < 3; c++) {
		int x0 = crops[c][0], y0 = crops[c][1], w = crops[c][2], h = 128;
		int64_t total = 0;
		for (int y = y0; y < y0 + h; y++) {
			for (int x = x0; x < x0 + w; x++) {
				g_crop[y][x] = 0;
				int32_t n1 = OwGrad2(seed + NOODLE_SEED_OFF, x, y, NOODLE_SCALE);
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
			for (int x = x0; x < x0 + w; x++) {
				if (g_crop[y][x] != 1 || g_vis[y][x]) continue;
				int head = 0, tail = 0;
				g_q[tail++] = y * kOwWorld2W + x;
				g_vis[y][x] = 1;
				int size = 0;
				while (head < tail) {
					int p = g_q[head++];
					int px = p % kOwWorld2W, py = p / kOwWorld2W;
					size++;
					for (int d = 0; d < 4; d++) {
						int nx = px + dx[d], ny = py + dy[d];
						if (nx < x0 || nx >= x0 + w || ny < y0 || ny >= y0 + h) continue;
						if (g_vis[ny][nx] || g_crop[ny][nx] != 1) continue;
						g_vis[ny][nx] = 1;
						g_q[tail++] = ny * kOwWorld2W + nx;
					}
				}
				if (size > best) best = size;
			}
		}
		printf("seed %llu: noodle crop %d,%d 256x128: %lld tiles, largest component %d (target >=200)\n",
			(unsigned long long)seed, x0, y0, (long long)total, best);
		CHECK(total > 0);
		CHECK(best >= 200);
	}
}

// Entrances (052 spec): in every 1024-column band, at least one surface
// column has air from the surface tile down at least 15 rows (the shaft).
static void CheckEntrances(uint64_t seed, const uint8_t world[kOwWorld2H][kOwWorld2W])
{
	int bands = kOwWorld2W / BAND_COLS;
	for (int band = 0; band < bands; band++) {
		int found = 0;
		int bestDepth = 0;
		for (int x = band * BAND_COLS; x < (band + 1) * BAND_COLS; x++) {
			int top = OwSurface2(seed, x);
			if (top < 1 || top >= kOwWorld2H) continue;
			if (world[top][x] != kMatAir) continue;  // Surface tile itself.
			int depth = 0;
			while (top + depth < kOwWorld2H - 4 && world[top + depth][x] == kMatAir)
				depth++;
			if (depth > bestDepth) bestDepth = depth;
			if (depth >= 15) {
				found = 1;
				break;
			}
		}
		printf("seed %llu: band %d entrance: deepest surface air run %d (target >=15, found %d)\n",
			(unsigned long long)seed, band, bestDepth, found);
		CHECK(found);
	}
}

// All 048 target checks for one seed. Underground = x in [4, 4092), rows
// below the surface, above the bedrock floor; shares are of the non-air
// tiles unless the target says otherwise. Prints measured vs target.
static void CheckSeed(uint64_t seed, uint8_t world[kOwWorld2H][kOwWorld2W])
{
	int surf[kOwWorld2W];
	for (int x = 0; x < kOwWorld2W; x++)
		surf[x] = OwSurface2(seed, x);
	int counts[kMatCount];
	int oreSeen[5];
	memset(counts, 0, sizeof(counts));
	memset(oreSeen, 0, sizeof(oreSeen));
	int oreOutside = 0;
	int caves = 0;
	for (int y = 0; y < kOwWorld2H; y++) {
		for (int x = 0; x < kOwWorld2W; x++) {
			int m = world[y][x];
			counts[m]++;
			if (m >= kMatCopper && m <= kMatGem) {
				int o = m - kMatCopper;
				if (y >= kOreY0[o] && y <= kOreY1[o])
					oreSeen[o]++;
				else
					oreOutside++;
			}
			if (m == kMatAir && x >= 4 && x < kOwWorld2W - 4 && y > surf[x])
				caves++;
		}
	}
	for (int o = 0; o < 5; o++) {
		printf("seed %llu: %s count %d\n",
			(unsigned long long)seed, kOreNames[o], oreSeen[o]);
		CHECK(oreSeen[o] > 0);
	}
	CHECK(oreOutside == 0);
	CHECK(caves > 0);  // Caves: air below the surface exists.

	// Underground shares (048): denominator = non-air tiles below the
	// surface, walls and floor excluded.
	int64_t under = 0;
	int64_t airUnder = 0;
	int64_t bandStone[5];
	memset(bandStone, 0, sizeof(bandStone));
	for (int y = 0; y < kOwWorld2H - 4; y++) {
		for (int x = 4; x < kOwWorld2W - 4; x++) {
			if (y <= surf[x]) continue;
			int m = world[y][x];
			if (m == kMatAir) { airUnder++; continue; }
			under++;
			if (m == kMatStone)
				for (int o = 0; o < 5; o++)
					if (y >= kOreY0[o] && y <= kOreY1[o]) bandStone[o]++;
		}
	}
	int64_t allUnder = under + airUnder;

	// Caves: air is 8-15% of the underground.
	printf("seed %llu: cave air %lld / %lld = %.2f%% (target 8-15%%)\n",
		(unsigned long long)seed, (long long)airUnder, (long long)allUnder,
		100.0 * (double)airUnder / (double)allUnder);
	CHECK(100 * airUnder >= 8 * allUnder && 100 * airUnder <= 15 * allUnder);

	// Stone at least 70% of the underground.
	printf("seed %llu: stone %.2f%% (target >=70%%)\n",
		(unsigned long long)seed, 100.0 * counts[kMatStone] / under);
	CHECK(100 * (int64_t)counts[kMatStone] >= 70 * under);

	// Gravel, clay, mud, ice: each 2-6%, in blobs >= ~6 tiles across
	// (mean vertical run >= 6).
	for (int p = 0; p < 4; p++) {
		int64_t tiles, runs, runSum;
		MatRunStats(world, kPatchMats[p], &tiles, &runs, &runSum);
		printf("seed %llu: %s %.2f%% (target 2-6%%), mean run %.1f (target >=6)\n",
			(unsigned long long)seed, kPatchNames[p],
			100.0 * counts[kPatchMats[p]] / under,
			runs ? (double)runSum / (double)runs : 0.0);
		CHECK(100 * (int64_t)counts[kPatchMats[p]] >= 2 * under);
		CHECK(100 * (int64_t)counts[kPatchMats[p]] <= 6 * under);
		CHECK(runSum >= 6 * runs);
	}

	// Ores: share of band stone in the target range, strict count order
	// copper > iron > silver > gold > gem.
	for (int o = 0; o < 5; o++) {
		printf("seed %llu: %s %.3f%% of band stone %lld (target %d.%02d-%d.%02d%%)\n",
			(unsigned long long)seed, kOreNames[o],
			bandStone[o] ? 100.0 * oreSeen[o] / bandStone[o] : 0.0,
			(long long)bandStone[o],
			kOrePctLo[o] / 100, kOrePctLo[o] % 100, kOrePctHi[o] / 100, kOrePctHi[o] % 100);
		CHECK(10000 * (int64_t)oreSeen[o] >= kOrePctLo[o] * bandStone[o]);
		CHECK(10000 * (int64_t)oreSeen[o] <= kOrePctHi[o] * bandStone[o]);
	}
	CHECK(oreSeen[0] > oreSeen[1] && oreSeen[1] > oreSeen[2] &&
		oreSeen[2] > oreSeen[3] && oreSeen[3] > oreSeen[4]);

	// 052 shapes: ore veins, tunnel connectivity, surface entrances.
	CheckOreVeins(seed, world);
	CheckNoodleConnect(seed);
	CheckEntrances(seed, world);

	// Noodle tunnels (052): tiles where the tunnel noise is inside its
	// threshold (below the cave-top band) are 1-3% of the underground, and
	// the deep air they carve is thin (vertical runs <= 3 for >= 25%).
	int64_t noodle = 0;
	int64_t deepAir = 0;
	int64_t deepAirThin = 0;
	for (int x = 4; x < kOwWorld2W - 4; x++) {
		for (int y = 0; y < kOwWorld2H - 4; y++) {
			if (y <= surf[x] + 20) continue;
			int32_t n1 = OwGrad2(seed + NOODLE_SEED_OFF, x, y, NOODLE_SCALE);
			if (n1 < 0) n1 = -n1;
			if (n1 < NOODLE_TH) noodle++;
			if (world[y][x] == kMatAir) {
				deepAir++;
				int run = 1;
				for (int yy = y + 1; yy < kOwWorld2H - 4 && world[yy][x] == kMatAir; yy++)
					run++;
				if (run <= 3) deepAirThin++;
			}
		}
	}
	printf("seed %llu: noodle tunnels %.2f%% of underground (target 1-3%%); "
		"thin deep air %.1f%% (target >=25%%)\n",
		(unsigned long long)seed, 100.0 * noodle / allUnder,
		deepAir ? 100.0 * deepAirThin / deepAir : 0.0);
	CHECK(100 * noodle >= 1 * allUnder && 100 * noodle <= 3 * allUnder);
	CHECK(4 * deepAirThin >= deepAir);

	// No cavern within 20 rows of the surface: every air run in the
	// band is at most 2 columns wide, and entrance shafts (052) are
	// exempt: they are allowed to be wider where they wind.
	int wideRuns = 0;
	int shaftCols[kOwWorld2W];
	memset(shaftCols, 0, sizeof(shaftCols));
	for (int band = 0; band < kOwWorld2W / BAND_COLS; band++) {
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
					if (wcol >= 0 && wcol < kOwWorld2W)
						shaftCols[wcol] = 1;
			}
		}
	}
	for (int x = 4; x < kOwWorld2W - 4; x++) {
		for (int y = surf[x] + 1; y <= surf[x] + 20 && y < kOwWorld2H - 4; y++) {
			if (world[y][x] != kMatAir) continue;
			if (shaftCols[x]) continue;  // Entrance shaft: exempt (052).
			int w = 1;
			for (int xx = x + 1; xx < kOwWorld2W - 4 && world[y][xx] == kMatAir; xx++) w++;
			for (int xx = x - 1; xx >= 4 && world[y][xx] == kMatAir; xx--) w++;
			if (w > 2) wideRuns++;
		}
	}
	printf("seed %llu: near-surface air runs wider than 2: %d (target 0)\n",
		(unsigned long long)seed, wideRuns);
	CHECK(wideRuns == 0);

	// Hills: the surface varies by >= 20 rows, plains flatter than snow.
	int sMin = 9999, sMax = -9999;
	int bMin[kBiomeCount], bMax[kBiomeCount];
	for (int bi = 0; bi < kBiomeCount; bi++) { bMin[bi] = 9999; bMax[bi] = -9999; }
	for (int x = 0; x < kOwWorld2W; x++) {
		if (surf[x] < sMin) sMin = surf[x];
		if (surf[x] > sMax) sMax = surf[x];
		int bi = OwBiomeAt(seed, x);
		if (surf[x] < bMin[bi]) bMin[bi] = surf[x];
		if (surf[x] > bMax[bi]) bMax[bi] = surf[x];
	}
	printf("seed %llu: surface rows %d..%d (range %d, target >=20); "
		"plains range %d < snow range %d\n",
		(unsigned long long)seed, sMin, sMax, sMax - sMin,
		bMax[kBiomePlains] - bMin[kBiomePlains], bMax[kBiomeSnow] - bMin[kBiomeSnow]);
	CHECK(sMax - sMin >= 20);
	CHECK(bMax[kBiomePlains] - bMin[kBiomePlains] < bMax[kBiomeSnow] - bMin[kBiomeSnow]);

	// Dirt: 3-6 rows under the surface everywhere except desert (sand).
	// Shafts carve air into the band, so the first three rows must be
	// dirt or air; row surf+7 must never be dirt (band is at most 6).
	int badDirt = 0, badDesert = 0;
	for (int x = 4; x < kOwWorld2W - 4; x++) {
		int want = OwBiomeAt(seed, x) == kBiomeDesert ? kMatSand : kMatDirt;
		for (int k = 1; k <= 3; k++) {
			int m = world[surf[x] + k][x];
			if (m != want && m != kMatAir) {
				if (want == kMatSand) badDesert++; else badDirt++;
				break;
			}
		}
		if (want == kMatDirt && world[surf[x] + 7][x] == kMatDirt) badDirt++;
	}
	printf("seed %llu: columns missing the 3-row dirt band: %d; desert sand band: %d "
		"(target 0/0)\n", (unsigned long long)seed, badDirt, badDesert);
	CHECK(badDirt == 0 && badDesert == 0);

	printf("seed %llu: stone %d dirt %d air-underground %d gravel %d clay %d mud %d ice %d\n",
		(unsigned long long)seed, counts[kMatStone], counts[kMatDirt], caves,
		counts[kMatGravel], counts[kMatClay], counts[kMatMud], counts[kMatIce]);
	CHECK(counts[kMatStone] > 0 && counts[kMatDirt] > 0);
	// All 4 biomes appear across the world.
	int biomeSeen[kBiomeCount];
	memset(biomeSeen, 0, sizeof(biomeSeen));
	for (int x = 0; x < kOwWorld2W; x++)
		biomeSeen[OwBiomeAt(seed, x)]++;
	for (int bi = 0; bi < kBiomeCount; bi++) {
		printf("seed %llu: biome %d columns %d\n", (unsigned long long)seed, bi, biomeSeen[bi]);
		CHECK(biomeSeen[bi] > 0);
	}
}

TEST_MAIN(
	uint8_t a[kOwChunk][kOwChunk];
	uint8_t b[kOwChunk][kOwChunk];
	static uint8_t world[kOwWorld2H][kOwWorld2W];

	// --- Determinism: FNV-1a over 200 underground chunks of seed 1 is fixed. ---
	{
		uint32_t h = 2166136261u;
		for (int i = 0; i < 200; i++) {
			OwGenChunk(1, i % (kOwWorld2W / kOwChunk), 5 + i / (kOwWorld2W / kOwChunk), a);
			uint32_t ch = FnvBuf(&a[0][0], kOwChunk * kOwChunk);
			h ^= ch;
			h *= 16777619u;
		}
		printf("200-chunk hash seed=1: %08x\n", h);
		if (kChunkGolden)
			CHECK(h == kChunkGolden);
		else
			printf("golden not set yet; paste the hash above into kChunkGolden\n");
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

	// --- Structure: bedrock walls, bedrock floor, air above the surface. ---
	{
		FillWorld(1, world);
		uint32_t hFwd = FnvBuf(&world[0][0], kOwWorld2H * kOwWorld2W);
		FillWorldRev(1, world);
		uint32_t hRev = FnvBuf(&world[0][0], kOwWorld2H * kOwWorld2W);
		CHECK(hFwd == hRev);  // Seam check: chunk order cannot change any tile.
		for (int y = 0; y < kOwWorld2H; y++) {
			for (int k = 0; k < 4; k++) {
				CHECK(world[y][k] == kMatBedrock);
				CHECK(world[y][kOwWorld2W - 1 - k] == kMatBedrock);
			}
			for (int k = 0; k < 4; k++)
				CHECK(world[kOwWorld2H - 1 - k][2000 + k] == kMatBedrock);
		}
		for (int x = 4; x < kOwWorld2W - 4; x++) {
			int surf = OwSurface2(1, x);
			CHECK(surf >= 100 && surf <= 150);  // Around row 120 (048 hills reach further).
			for (int y = 0; y < surf; y++)
				CHECK(world[y][x] == kMatAir);
		}
	}

	// --- Per seed: the 048 target proportions (seeds 1-3). ---
	for (int si = 0; si < 3; si++) {
		FillWorld(kSeeds[si], world);
		CheckSeed(kSeeds[si], world);
	}

	// --- Speed: all 128 x 16 chunks of one world (clock allowed in tests). ---
	{
		clock_t t0 = clock();
		FillWorld(1, world);
		double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
		printf("full world (2048 chunks): %.3f s\n", secs);
		CHECK(secs * 1000.0 < (double)SPEED_LIMIT_MS);
	}
)