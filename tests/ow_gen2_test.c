// Ticket 034/048 acceptance tests: determinism, seams, structure, ores, caves,
// biomes, material counts, the 048 target proportions (seeds 1-3) and
// generation speed. clock() is allowed here only.
#include "test.h"
#include "ow_gen2.h"
#include "ow_noise.h"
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

// Noodle tunnel parameters, mirrored from the generator (048): seed offset,
// noise scale, octaves and the |noise| threshold that carves a tunnel.
#define NOODLE_SEED_OFF 0x243F6A88u
#define NOODLE_SCALE    14
#define NOODLE_TH       350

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
static const uint32_t kChunkGolden = 0x617d432eu;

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

// Mirror of the generator's GenFractal2 (ow_gen2.c): amplitude-weighted sum
// of OwGrad2 layers, scale halving per octave, result in -kOwOne..kOwOne.
static int32_t GenFractal2Like(uint64_t seed, int x, int y, int scale, int octaves)
{
	int64_t sum = 0;
	int32_t amp = kOwOne, total = 0;
	for (int o = 0; o < octaves; o++) {
		int32_t s = scale >> o;
		if (s < 1) s = 1;
		sum += (int64_t)amp * OwGrad2(seed + (uint64_t)o * 0x9E3779B97F4A7C15ULL, x, y, s);
		total += amp;
		amp >>= 1;
		if (amp < 1) break;
	}
	int64_t out = sum / total;
	return (int32_t)(out > kOwOne ? kOwOne : out < -kOwOne ? -kOwOne : out);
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

	// Noodle tunnels: tiles whose noise is inside the tunnel threshold
	// (below the cave-top band) are 1-3% of the underground, and the
	// deep air they carve is thin (vertical runs <= 3 for >= 25%).
	int64_t noodle = 0;
	int64_t deepAir = 0;
	int64_t deepAirThin = 0;
	for (int x = 4; x < kOwWorld2W - 4; x++) {
		for (int y = 0; y < kOwWorld2H - 4; y++) {
			if (y <= surf[x] + 20) continue;
			int32_t n = GenFractal2Like(seed + NOODLE_SEED_OFF, x, y, NOODLE_SCALE, 2);
			if (n < 0) n = -n;
			if (n < NOODLE_TH) noodle++;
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
	// band is at most 2 columns wide (the entrance shafts).
	int wideRuns = 0;
	for (int x = 4; x < kOwWorld2W - 4; x++) {
		for (int y = surf[x] + 1; y <= surf[x] + 20 && y < kOwWorld2H - 4; y++) {
			if (world[y][x] != kMatAir) continue;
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