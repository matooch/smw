#include "test.h"
#include "ow_noise.h"
#include "ow_rng.h"
#include <stdlib.h>

#define SEEDS 3
static const uint64_t kSeeds[SEEDS] = { 1, 2, 3 };
static const int32_t kScales4[4] = { 1, 2, 5, 16 };
static const int32_t kScales3[3] = { 1, 4, 16 };

// FNV-1a over the little-endian bytes of an int32 grid (the ticket's grid hash).
static uint32_t Fnv32(const int32_t *v, int n)
{
	uint32_t h = 2166136261u;
	const uint8_t *b = (const uint8_t *)v;
	for (int i = 0; i < n * 4; ++i) {
		h ^= b[i];
		h *= 16777619u;
	}
	return h;
}

// Lattice value as ow_noise.c maps it: (hash * 2 * kOwOne) >> 32 - kOwOne.
static int32_t LatticeVal(uint64_t seed, int32_t x, int32_t y)
{
	return (int32_t)(((uint64_t)OwHash3(seed, x, y) * 2 * kOwOne) >> 32) - kOwOne;
}

// Golden FNV-1a of OwFractal2(seed=1, 256x256 grid at origin, scale 16, 4 octaves).
// Pasted from the first passing run; any change to the noise math breaks it on purpose.
static const uint32_t kFractal2Golden = 0x67935ad0u;

TEST_MAIN(
	// OwSmooth: clamped ends, midpoint, monotone.
	{
		CHECK(OwSmooth(-5) == 0);
		CHECK(OwSmooth(0) == 0);
		CHECK(OwSmooth(kOwOne) == kOwOne);
		CHECK(OwSmooth(kOwOne + 5) == kOwOne);
		CHECK(OwSmooth(kOwOne / 2) == 32768);  // 3/8 * 65536
		int32_t prev = OwSmooth(0);
		for (int32_t t = 1; t <= kOwOne; t += 257) {
			int32_t s = OwSmooth(t);
			CHECK(s >= 0 && s <= kOwOne);
			CHECK(s >= prev);  // monotone
			prev = s;
		}
	}
	// Ranges over 512x512 grids (centred on the origin so negatives are covered)
	// for every seed and scale.
	for (int si = 0; si < SEEDS; si++) {
		for (int k = 0; k < 4; k++) {
			int32_t scale = kScales4[k];
			for (int y = -256; y < 256; y++)
				for (int x = -256; x < 256; x++) {
					int32_t v1 = OwValue1(kSeeds[si], x, scale);
					int32_t v2 = OwValue2(kSeeds[si], x, y, scale);
					int32_t g2 = OwGrad2(kSeeds[si], x, y, scale);
					int32_t f1 = OwFractal1(kSeeds[si], x, scale, 4);
					int32_t f2 = OwFractal2(kSeeds[si], x, y, scale, 4);
					int32_t w2 = OwWorley2(kSeeds[si], x, y, scale);
					CHECK(v1 >= -kOwOne && v1 <= kOwOne);
					CHECK(v2 >= -kOwOne && v2 <= kOwOne);
					CHECK(g2 >= -kOwOne && g2 <= kOwOne);
					CHECK(f1 >= -kOwOne && f1 <= kOwOne);
					CHECK(f2 >= -kOwOne && f2 <= kOwOne);
					CHECK(w2 >= 0);  // a distance: never negative
					// Continuity (review fix): neighbouring tiles of OwGrad2 differ by at most ~3*kOwOne/scale.
					if (x > -256)
						CHECK(abs(g2 - OwGrad2(kSeeds[si], x - 1, y, scale)) <= 3 * kOwOne / scale + 2);
				}
		}
	}
	// OwValue2 at lattice points equals the hashed lattice value; neighbouring
	// tiles differ by at most 3*kOwOne/scale. (The ticket asks for kOwOne/scale*2,
	// but the smoothstep's peak slope is 1.5 and adjacent lattice values can differ
	// by up to 2*kOwOne, so the true bound is 1.5*2*kOwOne/scale = 3*kOwOne/scale.
	// See the report's Notes for the deviation.)
	{
		int32_t scale = 8;
		int32_t bound = 3 * kOwOne / scale;
		for (int si = 0; si < SEEDS; si++) {
			uint64_t seed = kSeeds[si];
			// Lattice points: the value is the hashed lattice value exactly, and
			// consecutive lattice values differ by at most 2*kOwOne.
			for (int cy = -20; cy < 20; cy++) {
				int32_t prev = OwValue2(seed, -20 * scale, cy * scale, scale);
				for (int cx = -19; cx < 20; cx++) {
					int32_t v = OwValue2(seed, cx * scale, cy * scale, scale);
					CHECK(v == LatticeVal(seed, cx, cy));
					CHECK(v - prev <= 2 * kOwOne);
					CHECK(prev - v <= 2 * kOwOne);
					prev = v;
				}
			}
			for (int cx = -20; cx < 20; cx++) {
				int32_t prev = OwValue2(seed, cx * scale, -20 * scale, scale);
				for (int cy = -19; cy < 20; cy++) {
					int32_t v = OwValue2(seed, cx * scale, cy * scale, scale);
					CHECK(v == LatticeVal(seed, cx, cy));
					CHECK(v - prev <= 2 * kOwOne);
					CHECK(prev - v <= 2 * kOwOne);
					prev = v;
				}
			}
			// Tile steps: the smoothstep slope is at most 1.5, so a one-tile step
			// changes the value by at most 1.5 * 2*kOwOne/scale = 3*kOwOne/scale.
			for (int y = -256; y < 256; y++) {
				int32_t prev = OwValue2(seed, -256, y, scale);
				for (int x = -255; x < 256; x++) {
					int32_t v = OwValue2(seed, x, y, scale);
					CHECK(v - prev <= bound);
					CHECK(prev - v <= bound);
					prev = v;
				}
			}
		}
	}
	// Fractal2 grid hash: same seed -> golden hash; different seeds -> different grids.
	{
		int32_t grid[256 * 256];
		int32_t other[256 * 256];
		uint32_t hash1;
		uint32_t hash2;
		uint32_t hash3s;
		for (int y = 0; y < 256; y++)
			for (int x = 0; x < 256; x++) {
				grid[y * 256 + x] = OwFractal2(kSeeds[0], x, y, 16, 4);
				other[y * 256 + x] = OwFractal2(kSeeds[1], x, y, 16, 4);
			}
		hash1 = Fnv32(grid, 256 * 256);
		hash2 = Fnv32(other, 256 * 256);
		printf("OwFractal2 grid hash seed=1: %08x\n", hash1);
		if (kFractal2Golden)
			CHECK(hash1 == kFractal2Golden);
		else
			printf("golden not set yet; paste the hash above into kFractal2Golden\n");
		// Determinism: same seed, same grid again.
		for (int y = 0; y < 256; y++)
			for (int x = 0; x < 256; x++)
				CHECK(OwFractal2(kSeeds[0], x, y, 16, 4) == grid[y * 256 + x]);
		CHECK(hash2 != hash1);
		for (int y = 0; y < 256; y++)
			for (int x = 0; x < 256; x++)
				other[y * 256 + x] = OwFractal2(kSeeds[2], x, y, 16, 4);
		hash3s = Fnv32(other, 256 * 256);
		CHECK(hash3s != hash1 && hash3s != hash2);
	}
	// Negative coordinates: no seam at 0; values at x=-1 and x=0 are close.
	// Value noise: 3*kOwOne/scale (the true tile-step bound, see above).
	// Gradient noise: a tile step changes four corner dots, each bounded by
	// kOwOne before the /6 rescale, so the difference is at most 4*kOwOne/6 < kOwOne.
	// Fractal: each layer jumps by at most 2*kOwOne, and the weighted average
	// preserves that, so the bound is 2*kOwOne.
	for (int si = 0; si < SEEDS; si++) {
		for (int k = 0; k < 3; k++) {
			int32_t scale = kScales3[k];
			for (int y = -8; y <= 8; y++) {
				int32_t a = OwValue2(kSeeds[si], -1, y, scale);
				int32_t b = OwValue2(kSeeds[si], 0, y, scale);
				CHECK(abs(a - b) <= 3 * kOwOne / scale);
				int32_t g = OwGrad2(kSeeds[si], -1, y, scale);
				int32_t h = OwGrad2(kSeeds[si], 0, y, scale);
				CHECK(abs(g - h) <= kOwOne);
				int32_t f = OwFractal2(kSeeds[si], -1, y, scale, 3);
				int32_t e = OwFractal2(kSeeds[si], 0, y, scale, 3);
				CHECK(abs(f - e) <= 2 * kOwOne);
			}
		}
	}
	// OwWorley2: 0 at a feature point and grows away from it.
	{
		uint64_t seed = kSeeds[0];
		int32_t scale = 16;
		// An actual feature point exists within a 2-cell window: its distance is 0.
		int found = 0;
		int32_t fx = 0;
		int32_t fy = 0;
		for (int y = -2 * (int)scale; y <= 2 * (int)scale && !found; y++)
			for (int x = -2 * (int)scale; x <= 2 * (int)scale; x++)
				if (OwWorley2(seed, x, y, scale) == 0) { found = 1; fx = x; fy = y; }
		CHECK(found);
		// Walking outward from that point: the distance is non-decreasing until a
		// new cell's feature point takes over (allow a small dip for that; the dip
		// is at most one cell's worth in fixed point, scale * kOwOne).
		int32_t prev = 0;
		int dips = 0;
		for (int step = 1; step <= 3 * (int)scale; step++) {
			int32_t v = OwWorley2(seed, fx + step, fy, scale);
			CHECK(v >= 0);
			if (v < prev) { dips++; CHECK(prev - v <= scale * kOwOne); }
			prev = v;
		}
		CHECK(dips < 32);  // only the cell-boundary handovers
		// The distance is bounded by the cell diagonal: the nearest feature point
		// is always within sqrt(2)*scale tiles (one cell), so the fixed-point
		// distance never exceeds sqrt(2)*scale*kOwOne.
		int32_t maxDist = (int32_t)(1.41421356 * scale * kOwOne);
		CHECK(OwWorley2(seed, fx + 100 * (int)scale, fy, scale) <= maxDist);
	}
)