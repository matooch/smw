// Pure biome map (ticket 055; BIOMES.md "Biome map"). See ow_biome.h.
//
// Surface families are regions of 300-900 columns along x, with 16-32 column
// blends between neighbouring regions; the underground is a stack of depth
// bands (surface band, upper caverns, deep caverns, lava layer) and the
// cavern bands hold pocket biomes seeded in Worley cells of about 80x60
// tiles. Every function is a pure function of (seed, coordinates):
// deterministic and unbounded in x, no seam at x = 0 (every cell mapping
// floors, ticket 054), integer only (WORKFLOW rule 7).
//
// Region layout: boundary B[b] sits between region b-1 and region b and is
// B[b] = b * 600 + jitter(b), with jitter in [-150, 150] hashed from b.
// Consecutive boundaries then differ by 600 + jitter difference, which is
// always in [300, 900]: region widths land exactly in the ticket's range,
// the boundary sequence is strictly increasing, and every boundary is one
// hash away (no walk), so a query is O(1) and pure. The region of column x
// is the largest b with B[b] <= x; because jitter is bounded, that b is
// within one of floor((x + 150) / 600), found in a couple of steps.
//
// Blend: boundary B[b] has its own width L in [16, 32] (hashed from b). The
// transition is the window [B[b] - L, B[b]) -- L columns entirely inside the
// left region -- and columns in it lerp from the left region's family
// (weight 0 at the left edge) to the right region's family (weight 256 at
// the last column of the window), monotonically. A caller that computes
// lerp(OwSurfaceBiome(x), *other, w/256) therefore gets a value that is
// continuous across the boundary: the last window column is already fully
// the right family, and the boundary column itself is outside the window
// with weight 0. Regions are >= 300 columns and windows <= 32, so windows
// never overlap and each column is in at most one transition (the window of
// boundary B[b] lies in region b-1, so a column only ever checks the right
// boundary of its own region). Outside, weight is 0 and *other is the
// column's own family.

#include "ow_biome.h"
#include "ow_fort.h"
#include "ow_world.h"
#include "ow_gen2.h"  // kOwWorld2H (the lava layer is measured from the floor).
#include "ow_noise.h"
#include "ow_rng.h"

// Floor division by a positive divisor: C truncates toward zero, so a plain
// x / d would mirror around x = 0. Floor division keeps negative x in the
// right cell (same as ow_gen2.c's GenFloorDiv, ticket 054).
static int BiomeFloorDiv(int n, int d)
{
	int q = n / d;
	if ((n % d) && ((n < 0) != (d < 0)))
		q--;
	return q;
}

// Region layout constants (ticket 055 spec).
enum {
	kBiomeLattice = 600,      // Boundary lattice: B[b] is near b * 600.
	kBiomeJitter = 150,       // Jitter range: widths stay in [300, 900].
	kBiomeBlendMin = 16,      // Narrowest region transition (columns).
	kBiomeBlendMax = 32,      // Widest region transition (columns).
	// Depth bands (ticket 055 spec): surface band to 30 rows below the
	// surface, lava layer the last 60 rows above the floor. The two cavern
	// bands split what is left at the midpoint of the cave start / deep rows
	// (ow_gen2.c constants) so the bands line up with the caves.
	kBiomeSurfaceBand = 30,
	kBiomeLavaRows = 60,
	kBiomeFloorRows = 4,
	kBiomeCavernStart = 140,  // Matches ow_gen2.c's kGenCaveStartRow.
	kBiomeCavernDeep = 420,   // Matches ow_gen2.c's kGenCaveDeepRow.
	kBiomePocketTop = 3,      // Pocket cell rows wholly inside the cavern bands (ticket 144).
	kBiomePocketBottom = 6,
	kBiomeCorner = 12,        // Corner radius of a pocket.
	// Boundary index bound: the generated world is x in [-1,000,000,
	// 1,000,000) (ticket 054), so boundaries run from about -1667 to
	// +1667; 4096 covers that with margin. Past the bound the layout
	// saturates, which only affects columns the world cannot generate.
	kBiomeWalkMax = 4096
};

// Seed offsets: independent hash lanes for layout, pocket gate and kind.
static const uint64_t kBiomeSeedLayout = 0x055B10CEu;
static const uint64_t kBiomeSeedPocket = 0x055B0C47u;
static const uint64_t kBiomeSeedKind = 0x055B1D7Au;

// Width of the transition at boundary B[b] (between region b-1 and b).
static int BiomeBoundaryWidth(uint64_t seed, int b)
{
	return kBiomeBlendMin + (int)(OwHash3(seed + kBiomeSeedLayout, b, 2)
		% (uint32_t)(kBiomeBlendMax - kBiomeBlendMin + 1));
}

// Position of boundary B[b]: the lattice point b * 600 shifted by a jitter
// in [-150, 150] hashed from b. Consecutive boundaries differ by
// 600 + jitter difference, always in [300, 900] (the ticket's region
// widths), so the sequence is strictly increasing and the layout has no
// seam at x = 0 (the jitter is a pure function of b, negative and positive
// b alike). One hash per boundary; b is clamped to the bound so the
// product cannot overflow for any int input.
int OwRegionStart(uint64_t seed, int b)
{
	if (b > kBiomeWalkMax) b = kBiomeWalkMax;
	if (b < -kBiomeWalkMax) b = -kBiomeWalkMax;
	int32_t j = (int32_t)(OwHash3(seed + kBiomeSeedLayout, b, 0)
		% (uint32_t)(2 * kBiomeJitter + 1)) - kBiomeJitter;
	return (int)((int64_t)b * kBiomeLattice + j);
}

// The region index containing column x: the k with B[k] <= x < B[k+1].
// B[k] is within 150 columns of 600 * k, so the answer is within one of
// floor((x + 150) / 600); the two loops below correct it in at most one
// step each. O(1) hashes, pure, no static state.
int OwSurfaceRegion(uint64_t seed, int x)
{
	int b = BiomeFloorDiv(x + kBiomeJitter, kBiomeLattice);
	if (b > kBiomeWalkMax) b = kBiomeWalkMax;
	if (b < -kBiomeWalkMax) b = -kBiomeWalkMax;
	while (b < kBiomeWalkMax && OwRegionStart(seed, b + 1) <= x)
		b++;
	while (b > -kBiomeWalkMax && OwRegionStart(seed, b) > x)
		b--;
	return b;
}

// Keep a village near spawn and a sky region far enough from it for
// the tower. Mirror the layout by seed and vary which side gets the forest.
static OwSurfaceFamily RegionFamily(uint64_t seed, int k)
{
	if (OwWorldRules() >= kOwBounded && k >= -3 && k <= 3) {
		uint32_t h = OwHash3(seed + kBiomeSeedLayout, 0, 1);
		if (h & 1) k = -k;
		if (k == 0 || k == -2) return kSurfaceKingdom;
		if (k == 2) return kSurfaceSky;
		if (k == -1 || k == 1) return (k == 1) == !!(h & 2) ? kSurfaceForest : kSurfaceNight;
		return kSurfacePlains;
	}
	return (OwSurfaceFamily)(OwHash3(seed + kBiomeSeedLayout, k, 1) % kSurfaceFamilyCount);
}

OwSurfaceFamily OwSurfaceBiome(uint64_t seed, int x)
{
	return RegionFamily(seed, OwSurfaceRegion(seed, x));
}

// Blend of column x: the transition it sits in (if any) and the weight
// toward the region right of that boundary. The window of boundary B[b] is
// [B[b] - L, B[b]), entirely inside region b-1, so a column x in region k is
// only ever inside the window of its right boundary B[k+1]: one check.
static int BiomeBlendAt(uint64_t seed, int x, int *boundary)
{
	int k = OwSurfaceRegion(seed, x);
	int b = k + 1;  // The right boundary of region k.
	int pos = OwRegionStart(seed, b);
	int L = BiomeBoundaryWidth(seed, b);
	if (x >= pos - L && x < pos) {
		int t = x - (pos - L);  // 0..L-1 from the left edge.
		// Weight t*256/(L-1): 0 at the left edge, 256 at the last column
		// of the window (t = L-1), monotonic non-decreasing. (L-1 >= 15,
		// so no division by zero.)
		*boundary = b;
		return (int)((int64_t)t * 256 / (L - 1));
	}
	*boundary = b;
	return -1;  // Outside every transition.
}

int OwSurfaceBlend(uint64_t seed, int x, int *other)
{
	int b;
	int w = BiomeBlendAt(seed, x, &b);
	if (w < 0) {
		if (other)
			*other = (int)OwSurfaceBiome(seed, x);
		return 0;
	}
	// *other is the family of the region right of boundary b (the region x
	// leans toward at weight 256; weight 0 is the left region, which is the
	// column's own region).
	if (other)
		*other = RegionFamily(seed, b);
	return w;
}

// --- Depth layers --------------------------------------------------------------

OwBiomeLayer OwLayerAt(int x, int y, int surfaceRow)
{
	(void)x;
	if (y < surfaceRow)
		return kOwLayerAboveSurface;
	if (y < surfaceRow + kBiomeSurfaceBand)
		return kOwLayerSurface;
	// Cavern layers: the lava layer is the last 60 rows above the floor.
	int lavaTop = kOwWorld2H - kBiomeFloorRows - kBiomeLavaRows;
	if (y >= lavaTop)
		return kOwLayerLava;
	int deepTop = (kBiomeCavernStart + kBiomeCavernDeep) / 2;
	if (y >= deepTop)
		return kOwLayerDeepCaverns;
	return kOwLayerUpperCaverns;
}

static OwBiomeId BiomeLayerBiome(OwBiomeLayer layer, OwSurfaceFamily fam)
{
	switch (layer) {
	case kOwLayerSurface: return (OwBiomeId)fam;
	case kOwLayerUpperCaverns: return kBiomeIdUpperCaverns;
	case kOwLayerDeepCaverns: return kBiomeIdDeepCaverns;
	case kOwLayerLava: return kBiomeIdLavaLayer;
	default: return (OwBiomeId)fam;
	}
}

// --- Pocket cells (Worley-style, ticket 055) ------------------------------------

void OwPocketCell(int x, int y, int *cx, int *cy)
{
	*cx = BiomeFloorDiv(x, kOwBiomePocketW);
	*cy = BiomeFloorDiv(y, kOwBiomePocketH);
}

OwBiomeId OwPocketKind(uint64_t seed, int cx, int cy)
{
	// Gate: 1 in 6 cells becomes a pocket (ticket 055).
	uint32_t gate = OwHash3(seed + kBiomeSeedPocket, cx, cy) >> 16;
	if (gate >= 65536u / 6u)
		return kBiomeIdCount;
	// Kind: the hash picks uniformly among the six pocket kinds. Depth
	// weights are applied by OwBiomeAt through the cell's layer (castle ruins
	// and lava cave deep only, root hollow shallow only).
	int kind = (int)((OwHash3(seed + kBiomeSeedKind, cx, cy) >> 8)
		% (uint32_t)(kBiomeIdCount - kBiomeIdFloodedMaze));
	return (OwBiomeId)(kBiomeIdFloodedMaze + kind);
}

// The biome of pocket cell (cx, cy) with the depth weights applied, or kBiomeIdCount.
static OwBiomeId BiomePocketAt(uint64_t seed, int cx, int cy)
{
	OwBiomeId pocket = OwPocketKind(seed, cx, cy);
	if (pocket == kBiomeIdCount)
		return pocket;
	// Depth weights (ticket 055): castle ruins and the lava cave are deep
	// only; the root hollow is shallow (upper caverns) only. A kind picked
	// for the wrong depth is remapped to the allowed kinds (the remaining
	// kinds share its probability), so every pocket cell still yields a
	// pocket and the coverage stays at the gate's 1/6. The cell's depth comes
	// from its centre row, so a pocket keeps one kind throughout.
	int centreY = cy * kOwBiomePocketH + kOwBiomePocketH / 2;
	int deep = centreY >= (kBiomeCavernStart + kBiomeCavernDeep) / 2;
	int idx = (int)pocket - (int)kBiomeIdFloodedMaze;  // 0..5.
	int wrong = deep ? pocket == kBiomeIdRootHollow
		: pocket == kBiomeIdCastleRuins || pocket == kBiomeIdLavaCave;
	if (wrong) {
		static const OwBiomeId kShallow[4] = {
			kBiomeIdFloodedMaze, kBiomeIdGhostCellar, kBiomeIdMushroomGrotto, kBiomeIdRootHollow
		};
		static const OwBiomeId kDeep[4] = {
			kBiomeIdFloodedMaze, kBiomeIdLavaCave, kBiomeIdGhostCellar, kBiomeIdCastleRuins
		};
		pocket = (deep ? kDeep : kShallow)[idx % 4];
	}
	// Half the deep ghost cellars are castle ruins instead, which are otherwise rare (BIOME_SHEETS section 4).
	if (deep && pocket == kBiomeIdGhostCellar && (OwHash3(seed + kBiomeSeedPocket, cx, cy) >> 20 & 1))
		return kBiomeIdCastleRuins;
	return pocket;
}

// Noise as 0..range-1.
static int BiomeJitter(int32_t noise, int range)
{
	int n = (int)(((int64_t)noise + kOwOne) * range >> 17);
	return n < range ? n : range - 1;
}

OwBiomeId OwPocketOrigin(uint64_t seed, int x, int y, int *x0, int *y0)
{
	const OwFortSite *site = OwFortRect(seed, x, y);
	if (site) {
		*x0 = site->left, *y0 = site->top;
		return site->biome;
	}
	// Only cells that lie wholly in the cavern bands: a pocket cut by the surface band or the lava layer would have
	// no room for a stronghold (60 x 30).
	int cx, cy;
	OwPocketCell(x, y, &cx, &cy);
	if (cy < kBiomePocketTop || cy > kBiomePocketBottom)
		return kBiomeIdCount;
	*x0 = cx * kOwBiomePocketW, *y0 = cy * kOwBiomePocketH;
	OwBiomeId b = BiomePocketAt(seed, cx, cy);
	// A stronghold's rectangle would cut the cell's pocket, and open its pools.
	for (int i = 0; b != kBiomeIdCount && i < 4; i++)
		if (OwFortRect(seed, *x0 + (i & 1) * (kOwBiomePocketW - 1), *y0 + (i >> 1) * (kOwBiomePocketH - 1)))
			return kBiomeIdCount;
	return b;
}

OwBiomeId OwDeepBiomeAt(uint64_t seed, int x, int y, int *depth)
{
	int lavaTop = kOwWorld2H - kBiomeFloorRows - kBiomeLavaRows;
	if (y >= lavaTop) {
		*depth = y - lavaTop + 1 - BiomeJitter(OwValue1(seed + kBiomeSeedPocket, x, 11), 8);
		return *depth > 0 ? kBiomeIdLavaLayer : kBiomeIdCount;
	}
	int x0, y0;
	OwBiomeId b = OwPocketOrigin(seed, x, y, &x0, &y0);
	if (b == kBiomeIdCount)
		return b;
	int u = x - x0, v = y - y0;
	int dx = u < kOwBiomePocketW / 2 ? u + 1 : kOwBiomePocketW - u;
	int dy = v < kOwBiomePocketH / 2 ? v + 1 : kOwBiomePocketH - v;
	int d = dx < dy ? dx : dy;
	if (d < kBiomeCorner && dx < kBiomeCorner && dy < kBiomeCorner) {  // Round the corners.
		int ex = kBiomeCorner - dx, ey = kBiomeCorner - dy, r = 0;
		while ((r + 1) * (r + 1) <= ex * ex + ey * ey)
			r++;
		d = kBiomeCorner - r;
	}
	*depth = d - BiomeJitter(OwGrad2(seed + kBiomeSeedPocket, x, y, 10), 6);
	return *depth > 0 ? b : kBiomeIdCount;
}

OwBiomeId OwBiomeAt(uint64_t seed, int x, int y, int surfaceRow)
{
	OwBiomeLayer layer = OwLayerAt(x, y, surfaceRow);
	// Pockets exist only in the cavern layers (ticket 055): the surface
	// band, the lava layer and the sky keep their layer biome.
	if (layer == kOwLayerUpperCaverns || layer == kOwLayerDeepCaverns) {
		int depth;
		OwBiomeId pocket = OwDeepBiomeAt(seed, x, y, &depth);
		if (pocket != kBiomeIdCount)
			return pocket;
	}
	return BiomeLayerBiome(layer, OwSurfaceBiome(seed, x));
}

// Region k always contains [600k+150,600k+449], even at maximum
// boundary jitter. Reserve a site at its centre in four of five regions.
int OwVillageSite(uint64_t seed, int x, int *leftOut)
{
	int offset = x % 600;
	if (offset < 0) offset += 600;
	if (offset < 260 || offset >= 340)
		return 0;
	int center = x - offset + 300;
	uint32_t h = OwHash3(seed + 110, center, 0);
	if ((OwWorldRules() < kOwBounded && h % 5 == 0) || OwSurfaceBiome(seed, center) != kSurfaceKingdom)
		return 0;
	int n = 3 + (h >> 8) % 4;
	int width = OwVillageWidth(n);
	int left = center - width / 2;
	if (x < left || x >= left + width || !OwInWorld(left) || !OwInWorld(left + width - 1))
		return 0;
	*leftOut = left;
	return n;
}
