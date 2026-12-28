// Ticket 055 acceptance tests: surface region widths (300-900 over 200,000
// columns, every family appears), blend widths (16-32 columns, monotonic),
// pocket coverage (10-25% of the cavern layers, every kind appears), castle
// ruins never above the deep layer, determinism, and no seam at negative x.
// Seeds 1-3. Integer only (WORKFLOW rule 7).
#include "test.h"
#include "ow_biome.h"
#include "ow_gen2.h"
#include "ow_rng.h"
#include <string.h>

static const uint64_t kSeeds[3] = { 1, 2, 3 };

#define MEASURE_COLS 200000

// Mirror of ow_biome.c's boundary layout (kept in sync by construction; if
// the generator changes its hashes this test fails on purpose):
// B[b] = b * 600 + jitter(b), jitter in [-150, 150] from the layout hash.
static const uint64_t kLayoutSeed = 0x055B10CEu;

static int MirBoundary(uint64_t seed, int b)
{
	int32_t j = (int32_t)(OwHash3(seed + kLayoutSeed, b, 0) % 301u) - 150;
	return b * 600 + j;
}

static int MirFamily(uint64_t seed, int b)
{
	return (int)(OwHash3(seed + kLayoutSeed, b, 1) % (uint32_t)kSurfaceFamilyCount);
}

static int MirBlend(uint64_t seed, int b)
{
	return 16 + (int)(OwHash3(seed + kLayoutSeed, b, 2) % 17u);
}

// --- Surface regions ------------------------------------------------------------

// Region widths over the window [0, MEASURE_COLS): collect the boundaries
// that fall in the window, check the region widths between consecutive
// boundaries are 300-900, that every family appears, and that the public
// API agrees with the mirrored layout on every column of the window.
static void CheckRegions(uint64_t seed)
{
	int bnds[1024];
	int nb = 0;
	// Boundaries near the window: B[b] is within 150 of 600 * b.
	for (int b = -2; b < MEASURE_COLS / 600 + 3; b++) {
		int p = MirBoundary(seed, b);
		if (p >= 0 && p < MEASURE_COLS)
			bnds[nb++] = b;
	}
	CHECK(nb > 200);  // 200,000 columns / 900 max width: at least ~222.

	int minW = 999999, maxW = 0;
	int seen[kSurfaceFamilyCount];
	memset(seen, 0, sizeof(seen));
	for (int i = 0; i + 1 < nb; i++) {
		int w = MirBoundary(seed, bnds[i + 1]) - MirBoundary(seed, bnds[i]);
		CHECK(w >= 300 && w <= 900);
		if (w < minW) minW = w;
		if (w > maxW) maxW = w;
	}
	// Every family appears: each region overlapping the window counts.
	for (int i = 0; i < nb; i++)
		seen[MirFamily(seed, bnds[i])]++;
	seen[MirFamily(seed, bnds[nb - 1])]++;  // The region after the last boundary.
	int fams = 0;
	for (int f = 0; f < kSurfaceFamilyCount; f++)
		if (seen[f] > 0) fams++;
	CHECK(fams == kSurfaceFamilyCount);

	// The public API agrees with the mirrored layout on every column: the
	// region of x is the mirrored boundary index with B[b] <= x < B[b+1].
	for (int x = 0; x < MEASURE_COLS; x++) {
		int b = (x + 150) / 600;
		while (MirBoundary(seed, b + 1) <= x) b++;
		while (MirBoundary(seed, b) > x) b--;
		CHECK(OwSurfaceBiome(seed, x) == (OwSurfaceFamily)MirFamily(seed, b));
	}
	printf("seed %llu: %d boundaries over %d columns, widths %d..%d (target 300-900), all surface families\n",
		(unsigned long long)seed, nb, MEASURE_COLS, minW, maxW);
}

// --- Blends ----------------------------------------------------------------------

// Every boundary's transition is 16-32 columns wide (the window is
// [B[b] - L, B[b)), inside the left region), the weight is 0 at the left
// edge, 256 at the right edge and monotonic in between; *other inside the
// window is the family right of the boundary; outside, weight is 0 and
// *other is the column's own family. The lerped value lerp(self, other, w)
// is continuous across the boundary.
static void CheckBlends(uint64_t seed)
{
	int minL = 999999, maxL = 0;
	int nb = 0;
	for (int b = -2; b < MEASURE_COLS / 600 + 3; b++) {
		int pos = MirBoundary(seed, b);
		if (pos < 0 || pos >= MEASURE_COLS)
			continue;
		nb++;
		int L = MirBlend(seed, b);
		if (L < minL) minL = L;
		if (L > maxL) maxL = L;
		int prev = -1;
		for (int t = 0; t < L; t++) {
			int x = pos - L + t;
			int other = -1;
			int w = OwSurfaceBlend(seed, x, &other);
			CHECK(w >= 0 && w <= 256);
			CHECK(w >= prev);  // Monotonic non-decreasing.
			prev = w;
			if (t == 0)
				CHECK(w == 0);
			// *other is the family of the region right of the boundary.
			CHECK(other == MirFamily(seed, b));
		}
		CHECK(prev == 256);
		// Just outside: no blending, *other is the own family. Left of the
		// window the column is in the left region (b-1); the boundary column
		// itself is in the right region (b).
		int other = -1;
		CHECK(OwSurfaceBlend(seed, pos - L - 1, &other) == 0);
		CHECK(other == MirFamily(seed, b - 1));
		CHECK(OwSurfaceBlend(seed, pos, &other) == 0);
		CHECK(other == MirFamily(seed, b));
		// Continuity of lerp(self, other, w) across the boundary: the last
		// window column and the boundary column agree on the blended value.
		int o1 = -1, o2 = -1;
		int w1 = OwSurfaceBlend(seed, pos - 1, &o1);
		int w2 = OwSurfaceBlend(seed, pos, &o2);
		int s1 = (int)OwSurfaceBiome(seed, pos - 1);
		int s2 = (int)OwSurfaceBiome(seed, pos);
		int v1 = s1 + (o1 - s1) * w1 / 256;
		int v2 = s2 + (o2 - s2) * w2 / 256;
		CHECK(v1 == v2);
	}
	CHECK(nb > 200);
	CHECK(minL >= 16 && maxL <= 32);
	printf("seed %llu: %d blends over %d columns, widths %d..%d (target 16-32), monotonic 0..256, continuous\n",
		(unsigned long long)seed, nb, MEASURE_COLS, minL, maxL);
}

// --- Pockets -----------------------------------------------------------------------

// Pocket coverage over the cavern layers (rows 170..447 are cavern for every
// surface row in the world): the share of cavern tiles that are pocket
// biomes (target 10-25%), every pocket kind appears, and castle ruins never
// appear above the deep layer.
static void CheckPockets(uint64_t seed)
{
	const int y0 = 170, y1 = 447;
	int64_t total = 0, pocket = 0;
	int64_t kindSeen[6] = { 0 };
	int castleAboveDeep = 0;
	int deepTop = (140 + 420) / 2;  // 280: the deep layer's first row.
	for (int x = 0; x < MEASURE_COLS; x++) {
		for (int y = y0; y <= y1; y++) {
			total++;
			int b = OwBiomeAt(seed, x, y, 120);
			if (b >= kBiomeIdFloodedMaze && b < kBiomeIdCount) {
				pocket++;
				kindSeen[b - kBiomeIdFloodedMaze]++;
				if (b == kBiomeIdCastleRuins && y < deepTop)
					castleAboveDeep++;
			}
		}
	}
	int pct1000 = (int)(pocket * 1000 / total);  // Per mille, integer only.
	printf("seed %llu: pockets %d.%02d%% of cavern tiles (target 10-25%%), kinds:",
		(unsigned long long)seed, pct1000 / 10, pct1000 % 10);
	for (int i = 0; i < 6; i++)
		printf(" %d", (int)kindSeen[i]);
	printf("\n");
	CHECK(pct1000 >= 100 && pct1000 <= 250);
	for (int i = 0; i < 6; i++)
		CHECK(kindSeen[i] > 0);
	CHECK(castleAboveDeep == 0);
}

// --- Determinism and seams ----------------------------------------------------------

static void CheckDeterminism(uint64_t seed)
{
	// Same seed -> same answers, at negative x too.
	for (int i = 0; i < 1000; i++) {
		int x = (i * 7919) % MEASURE_COLS - MEASURE_COLS / 2;  // +-100,000.
		int y = 100 + (i * 104729) % 400;
		int surf = 120;
		CHECK(OwBiomeAt(seed, x, y, surf) == OwBiomeAt(seed, x, y, surf));
		int other = -1;
		int w1 = OwSurfaceBlend(seed, x, &other);
		int o1 = other;
		int w2 = OwSurfaceBlend(seed, x, &other);
		CHECK(w1 == w2);
		CHECK(o1 == other);
		CHECK(OwSurfaceBiome(seed, x) == OwSurfaceBiome(seed, x));
	}
	// No seam at negative x: the layout is a pure function of the boundary
	// index (floored mapping, no mirror), so columns around 0 behave like
	// any others. Check the boundary sequence is strictly increasing across
	// 0 and that families are valid on both sides.
	int prevB = -2000000000;
	for (int b = -40; b <= 40; b++) {
		int p = MirBoundary(seed, b);
		CHECK(p > prevB);  // Strictly increasing across x = 0.
		prevB = p;
	}
	for (int x = -5000; x <= 5000; x++) {
		int fam = (int)OwSurfaceBiome(seed, x);
		CHECK(fam >= 0 && fam < kSurfaceFamilyCount);
	}
	// Pocket cells floor, so negative coordinates land in the right cell;
	// both sides yield valid kinds.
	int a = OwPocketKind(seed, -1, 3);
	int b = OwPocketKind(seed, 0, 3);
	CHECK(a == kBiomeIdCount || (a >= kBiomeIdFloodedMaze && a < kBiomeIdCount));
	CHECK(b == kBiomeIdCount || (b >= kBiomeIdFloodedMaze && b < kBiomeIdCount));
}

TEST_MAIN(
	for (int si = 0; si < 3; si++) {
		uint64_t seed = kSeeds[si];
		printf("--- seed %llu ---\n", (unsigned long long)seed);
		CheckRegions(seed);
		CheckBlends(seed);
		CheckPockets(seed);
		CheckDeterminism(seed);
	}
	// The generator still uses the biome map: a smoke check that ow_gen2.c
	// compiled against 055 and the surface stays in its band.
	CHECK(OwSurface2(1, 0) >= 80 && OwSurface2(1, 0) <= 160);
)