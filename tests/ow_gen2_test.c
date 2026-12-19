// Ticket 034 acceptance tests: determinism, seams, structure, ores, caves,
// biomes, material counts and generation speed. clock() is allowed here only.
#include "test.h"
#include "ow_gen2.h"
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

// Golden FNV-1a over 200 chunks (cx = i % 128, cy = i / 128) of seed 1.
// Pasted from the first passing run; any generator change breaks it on purpose.
static const uint32_t kChunkGolden = 0xf133a9adu;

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

TEST_MAIN(
	uint8_t a[kOwChunk][kOwChunk];
	uint8_t b[kOwChunk][kOwChunk];
	static uint8_t world[kOwWorld2H][kOwWorld2W];

	// --- Determinism: FNV-1a over 200 chunks of seed 1 is fixed. ---
	{
		uint32_t h = 2166136261u;
		for (int i = 0; i < 200; i++) {
			OwGenChunk(1, i % (kOwWorld2W / kOwChunk), i / (kOwWorld2W / kOwChunk), a);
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
			CHECK(surf >= 100 && surf <= 140);  // Around row 120.
			for (int y = 0; y < surf; y++)
				CHECK(world[y][x] == kMatAir);
		}
	}

	// --- Per seed: ores in range, caves, biomes, material counts. ---
	{
		int surf[kOwWorld2W];
		for (int si = 0; si < 3; si++) {
			uint64_t seed = kSeeds[si];
			FillWorld(seed, world);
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
				printf("seed %llu: %s count %d\n", (unsigned long long)seed, kOreNames[o], oreSeen[o]);
				CHECK(oreSeen[o] > 0);
			}
			CHECK(oreOutside == 0);
			CHECK(caves > 0);  // Caves: air below the surface exists.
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
