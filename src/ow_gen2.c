// Open-world chunk generator v2 (ticket 034, unbounded width in 054, biome
// map from ow_biome.c in 055). See ow_gen2.h.
//
// Pure: every tile of the (unbounded across, 512 deep) world is a function of
// (seed, world x, world y) only -- no chunk index, no state, no stream order --
// so chunks join seamlessly. Integers only (WORKFLOW rule 7): no floats, no
// rand, no clock reads. Ticket 054: no side walls, chunk cx in [-31250, 31249]
// (tile x in [-1,000,000, 999,999]); every product that can pass 2^31 at that
// range uses int64_t, and every coordinate->cell division floors so negative
// coordinates land in the right cell (no seam or mirror at x = 0).
//
// Layers (tuned constants below):
//   1. Biomes: OwFractal1 at ~600-column scale, value split into 4 bands.
//   2. Surface: around row 120, OwFractal1 hills, amplitude per biome;
//      the last 4 rows are bedrock floor (walls removed by 054).
//   3. Materials: biome top tile, 3-6 dirt rows (sand in desert), stone below;
//      gravel/clay patches in stone everywhere; mud below the mud row; ice in
//      snow columns. Patch scales are large (ticket 048) so materials form
//      blobs, not speckle.
//   4. Caves: noodle tunnels (two large-scale noises ANDed near zero, so
//      they form connected winding passages -- ticket 052) plus caverns (a
//      larger-scale OwFractal2 above a threshold that lowers with depth, and
//      only well below the surface); 1-2 winding shafts 2 columns wide per
//      biome band reach the surface as entrances (052).
//   5. Ores: small connected veins (3-8 tiles, ticket 052) seeded per 8x8
//      cell from OwHash3, gated by each ore's depth band; rarer = deeper.
//   6. Underground biomes (ticket 144): inside a pocket or the lava layer the
//      shape comes from ow_pocket.c instead of 4, and ores only replace rock.

#include "ow_gen2.h"
#include "ow_biome.h"
#include "ow_noise.h"
#include "ow_pocket.h"
#include "ow_rng.h"

// Floor division by a positive divisor (ticket 054): C truncates toward zero,
// and trunc(-x/d) == -trunc(x/d), so truncated cell ownership would be a
// mirror image around x = 0 (shaft bands and ore cells symmetric across 0).
// Every coordinate -> cell mapping below floors, so the world is seamless and
// asymmetric across x = 0 (ticket 054's no-symmetry requirement).
static int GenFloorDiv(int n, int d)
{
	int q = n / d;
	if ((n % d) && ((n < 0) != (d < 0)))
		q--;
	return q;
}

// NOTE (report 034): ow_noise.c's OwFractal1/OwFractal2 saturate to +-kOwOne
// almost everywhere (FractalSum multiplies the weighted average by kOwOne a
// second time, so the clamp always fires -- see the report's Notes). The ticket
// says not to touch other files, so this file composes the same fractal sums
// locally from the sound 032 primitives (OwValue1, OwGrad2): amplitude-weighted
// average of layers whose scale halves each octave, result in -kOwOne..kOwOne.
static int32_t GenFractal1(uint64_t seed, int32_t x, int32_t scale, int octaves)
{
	if (scale < 1) scale = 1;
	if (octaves < 1) octaves = 1;
	int64_t sum = 0;
	int32_t amp = kOwOne, total = 0;
	for (int o = 0; o < octaves; o++) {
		int32_t s = scale >> o;
		if (s < 1) s = 1;
		sum += (int64_t)amp * OwValue1(seed + (uint64_t)o * 0x9E3779B97F4A7C15ULL, x, s);
		total += amp;
		amp >>= 1;
		if (amp < 1) break;
	}
	int64_t out = sum / total;  // Weighted average: stays in -kOwOne..kOwOne.
	return (int32_t)(out > kOwOne ? kOwOne : out < -kOwOne ? -kOwOne : out);
}

static int32_t GenFractal2(uint64_t seed, int32_t x, int32_t y, int32_t scale, int octaves)
{
	if (scale < 1) scale = 1;
	if (octaves < 1) octaves = 1;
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

enum {
	kGenSurfaceRow = 120,   // Mean surface row (0 = top of world)
	kGenFloorRows = 4,      // Bedrock rows at the world bottom
	kGenBiomeScale = 600,   // Columns per biome feature (bands come out >= ~150 wide)
	kGenHillScale = 220,    // Surface hill noise scale
	kGenHillOctaves = 3,
	kGenDirtMin = 3,        // Dirt band rows below the top tile (hash picks 3..6)
	kGenDirtMax = 6,
	kGenMudRow = 300,       // Mud patches start at this row
	kGenCaveTop = 20,       // No cave within this many rows of the surface (048)
	kGenNoodleScale = 144,  // Noodle tunnel noise scale (052: see GenIsCave note)
	kGenNoodleTh = 600,     // |noise| below this carves the tunnel (of kOwOne)
	kGenCavernScale = 48,   // Cavern noise scale
	kGenCavernOctaves = 3,
	kGenCavernTopTh = 21000,  // Cavern threshold at the cave start depth (048)
	kGenCavernMinTh = 15000,  // Cavern threshold at/below kGenCaveDeepRow
	kGenCaveStartRow = 140,   // Depth where the cavern threshold starts falling
	kGenCaveDeepRow = 420,    // Depth where the cavern threshold bottoms out
	kGenShaftLen = 96,      // Surface entrance shaft length (rows); 052 wants
	                        // >= 15 rows of air from the surface down, and
	                        // the first cave is typically 21-60 rows below
	                        // the surface (report 052 measures the depth)
	kGenShaftWidth = 2,     // Shaft columns carved per row (052: 2-3 wide)
	kGenShaftSpread = 6,    // Max horizontal drift of a shaft (columns)
	kGenBand = 1024,        // Columns per biome band (one entrance group per band)
	kGenPatchScale = 32,    // Gravel/clay/mud/ice patch scale (048: 24-64 blobs)
	kGenCell = 8            // Ore vein seeding cell size (052)
};

// Per-ore vein shape (ticket 052). Each 8x8 cell seeds at most one vein of
// one kind: `kindLo`/`kindHi` are the cell hash's kind band (cells whose
// kind hash lands in the band seed this ore's vein), and `gate` is the
// density gate (a cell seeds its vein only when its gate hash passes). The
// gates are tuned so each ore's tile share stays in the 048 range (report
// 052). Bands are ordered copper (most common) .. gem (rarest) so the strict
// count order copper > iron > silver > gold > gem holds.
typedef struct GenOre {
	int y0, y1;
	int kindLo, kindHi;  // Cell kind-hash band for this ore (of 65536)
	int gate;            // Density gate threshold (higher = more veins)
	OwMat material;
} GenOre;

// Depth bands are ordered by their start and end rows.
// 048 targets kept: share of stone in the ore's own depth band, copper
// 1.5-3%, iron 1-2%, silver 0.5-1.2%, gold 0.3-0.8%, gem 0.05-0.2%, with a
// strict count order copper > iron > silver > gold > gem.
//
// Density math (report 052): one vein per cell, mean 4 tiles. The kind bands
// give each ore a share of all cells (copper widest, gems narrowest -- with
// equal bands copper could not reach its 1.5% minimum even at gate 100%),
// and the gates scale each ore within its band. Targets: copper ~2.8% of its
// band's stone, iron ~1.1%, silver ~0.7%, gold ~0.5%, gem ~0.1%, which also
// fixes the strict count order with margin (copper ~12k tiles > iron ~7k >
// silver ~5k > gold ~3k > gem ~0.3k).
static const GenOre kOres[] = {
	{ 130, 250,     0, 29491, 49152, kMatCopper },  // copper: most common
	{ 180, 350, 29491, 45875, 49152, kMatIron },  // iron
	{ 250, 450, 45875, 55705, 48300, kMatSilver },  // silver
	{ 330, 500, 55705, 62259, 51900, kMatGold },  // gold
	{ 420, 500, 62259, 65536, 20900, kMatGem },  // gems: rarest
	{ 450, 507,     0, 29491,  8600, kMatNova }   // nova shares the copper hash band
};
enum { kOreCount = (int)(sizeof(kOres) / sizeof(kOres[0])) };

// ---------------------------------------------------------------------------
// Biomes and surface (ticket 055: the biome map lives in ow_biome.c)

// Surface family of column x (the region's family, from OwSurfaceBiome).
OwSurfaceFamily OwSurfaceBiomeOf(uint64_t seed, int x)
{
	return OwSurfaceBiome(seed, x);
}

// Hill amplitude per surface family (rows). Ticket 048: real hills (surface
// varies >= 20 rows), plains flatter than the taller families.
static const int32_t kFamilyAmp[kSurfaceFamilyCount] = { 6, 20, 12, 32, 4 };

// Material variant of a column: each plains region is wholly meadow, desert or snowfield, 1 in 3 each (ticket 144;
// before, 300-column stripes crossed every family). The variant picks sand or snow for the surface and dirt band.
OwGenVariant OwColumnVariant(uint64_t seed, int x)
{
	if (OwSurfaceBiome(seed, x) != kSurfacePlains)
		return kVariantPlain;
	return (OwGenVariant)(OwHash3(seed + 0x055B4A81u, OwSurfaceRegion(seed, x), 7) % 3u);
}

int OwSurface2(uint64_t seed, int x)
{
	int left;
	int houses = OwVillageSite(seed, x, &left);
	if (houses) x = left + OwVillageWidth(houses) / 2;
	int32_t v = GenFractal1(seed + 0x51ED270u, x, kGenHillScale, kGenHillOctaves);
	int32_t amp = kFamilyAmp[OwSurfaceBiome(seed, x)];
	// Blend the amplitude across a region transition (ticket 055): inside a
	// blend the surface height lerps between the two families' amplitudes, so
	// the surface has no step at a region boundary. Outside a blend the weight
	// is 0 and *other is the column's own family, so the lerp is a no-op.
	int other = 0;
	int w = OwSurfaceBlend(seed, x, &other);
	int32_t amp2 = kFamilyAmp[other];
	amp = amp + (int32_t)((int64_t)(amp2 - amp) * w / 256);
	return kGenSurfaceRow - (int)((int64_t)v * amp >> 16);
}

// ---------------------------------------------------------------------------
// Materials below the surface (all take the precomputed surface/biome)

static int GenDirtDepth(uint64_t seed, int x)
{
	return kGenDirtMin + (int)(OwHash3(seed + 0x9E3779B1u, x, 1) % (uint32_t)(kGenDirtMax - kGenDirtMin + 1));
}

// Base material at column x, row y (surface row inclusive). The material
// variant (ticket 055: desert and snow are variants of plains) picks sand,
// snow or the plain grass/dirt.
static OwMat GenBaseMat(uint64_t seed, int x, int y, int surf, OwGenVariant variant)
{
	if (y == surf) {
		if (variant == kVariantDesert) return kMatSand;
		if (variant == kVariantSnow) return kMatSnow;
		return kMatGrass;
	}
	if (y < surf + 1 + GenDirtDepth(seed, x))
		return variant == kVariantDesert ? kMatSand : kMatDirt;
	return kMatStone;
}

// Stone patches: gravel and clay everywhere, ice in snow columns, mud below
// the mud row. Each is a GenFractal2 threshold with its own seed offset and a
// large common scale (ticket 048) so they form blobs of a dozen tiles or so
// instead of speckle. Thresholds from the measured distribution (report 048):
// scale 32, 2 octaves, coverage of the stone region: gravel 23424 (~3.3%
// before caves, ~5.5% of the final underground), clay 23424, mud 22400
// (~4% of the rows below the mud row), ice 14500 (~17% of the snow columns,
// ~2-3.5% of the whole underground since snow is only ~16-27% of columns).
static OwMat GenStonePatch(uint64_t seed, int x, int y, OwGenVariant variant)
{
	if (y >= 40 && y <= 250 && OwHash3(seed + 0xC0A1u, x, y) % 160 == 0)
		return kMatCoal;
	int32_t g = GenFractal2(seed + 0x6A09E667u, x, y, kGenPatchScale, 2);
	if (g > 23424) return kMatGravel;
	int32_t c = GenFractal2(seed + 0xBB67AE85u, x, y, kGenPatchScale, 2);
	if (c > 23424) return kMatClay;
	if (y > kGenMudRow) {
		int32_t m = GenFractal2(seed + 0x3C6EF372u, x, y, kGenPatchScale, 2);
		if (m > 22400) return kMatMud;
	}
	if (variant == kVariantSnow) {
		int32_t i = GenFractal2(seed + 0xA54FF53Au, x, y, kGenPatchScale, 2);
		if (i > 14500) return kMatIce;
	}
	return kMatStone;
}

// ---------------------------------------------------------------------------
// Caves

// Caves: no cavern within kGenCaveTop rows of the surface (only the entrance
// shafts reach up), and the cavern threshold is high enough that cave air
// stays 8-15% of the underground (ticket 048).
//
// Noodle tunnels (ticket 052): carved where one large-scale gradient noise
// is near its zero crossing (|n| < kGenNoodleTh). The zero crossing of a
// smooth noise is a line, so this carves connected winding passages 1-2
// tiles wide instead of the scattered dots the scale-14 noise produced.
//
// Why one noise at scale 144 and not two ANDed at scale 24-40 (the ticket's
// suggestion): measured over seeds 1-3 and six 256x128 crops, every
// 24-40-scale configuration that keeps the tunnels at 1-3% of the
// underground has a largest 4-connected component of only ~7-35 tiles (the
// lines pinch apart at the pixel grid); reaching a >= 200-tile component
// needs ~7-11% share at those scales, and ANDing two noises fragments the
// network further instead of joining it (report 052 has the full sweep).
// Scale 144 is the smallest scale whose zero-crossing network percolates
// within the 1-3% share budget, with >= 200-tile components to spare.
static int GenIsCave(uint64_t seed, int x, int y, int surf)
{
	if (y <= surf + kGenCaveTop)
		return 0;  // Keep the ground under the surface intact.
	int32_t n1 = OwGrad2(seed + 0x243F6A88u, x, y, kGenNoodleScale);
	if (n1 < kGenNoodleTh && n1 > -kGenNoodleTh)
		return 1;  // Noodle tunnel: noise near its zero crossing.
	return OwCavern(seed, x, y);
}

int OwCavern(uint64_t seed, int x, int y)
{
	int depth = y - kGenCaveStartRow;
	if (depth < 0)
		depth = 0;
	int32_t th = kGenCavernTopTh;
	if (depth < kGenCaveDeepRow - kGenCaveStartRow)
		th -= (int32_t)((int64_t)(kGenCavernTopTh - kGenCavernMinTh) * depth
			/ (kGenCaveDeepRow - kGenCaveStartRow));
	if (th < kGenCavernMinTh)
		th = kGenCavernMinTh;
	int32_t c = GenFractal2(seed + 0xB7E15162u, x, y, kGenCavernScale, kGenCavernOctaves);
	return c > th;
}

// Surface entrances (ticket 052): 1-2 shafts per band of kGenBand columns,
// kGenShaftWidth columns wide, from the surface down kGenShaftLen rows --
// long enough to reach the first cave (>= 15 rows deep, spec). The count,
// columns and winding all come from hashes of (seed, band), so any chunk
// call carves the same shafts regardless of call order.
static int GenShaftColumn(uint64_t seed, int band, int k)
{
	return band * kGenBand + (int)(OwHash3(seed + 0x13198A2Eu, band, 1 + k) % (uint32_t)kGenBand);
}

int OwShaftNear(uint64_t seed, int x, int d)
{
	for (int band = GenFloorDiv(x - d, kGenBand); band <= GenFloorDiv(x + d, kGenBand); band++)
		for (int k = 0; k <= (int)(OwHash3(seed + 0x13198A2Eu, band, 0) % 2u); k++) {
			int col = GenShaftColumn(seed, band, k);
			if (x >= col - d && x <= col + d) return 1;
		}
	return 0;
}

static int GenShaftCarve(uint64_t seed, int x, int y, int surf)
{
	int band = GenFloorDiv(x, kGenBand);  // Floor: no mirror symmetry at x = 0 (054).
	int count = 1 + (int)(OwHash3(seed + 0x13198A2Eu, band, 0) % 2u);
	for (int k = 0; k < count; k++) {
		int col = GenShaftColumn(seed, band, k);
		int top = OwSurface2(seed, col);
		if (y < top || y >= top + kGenShaftLen)
			continue;
		// Winding: the top rows are perfectly vertical (so the entrance
		// column has a straight air run of 15+ rows, the 052 entrance test),
		// then a gentle drift per row, clamped so the shaft stays walkable.
		int32_t drift = (int32_t)(OwHash3(seed + 0x13198A2Eu, band, 100 + k) % 9u) - 4;  // -4..4
		int dy = y - top;
		int colAtY = col;
		if (dy > 16)
			colAtY = col + (int)((int64_t)drift * (dy - 16) / 32);
		if (colAtY - col > kGenShaftSpread) colAtY = col + kGenShaftSpread;
		if (col - colAtY > kGenShaftSpread) colAtY = col - kGenShaftSpread;
		// Width: kGenShaftWidth columns around the winding centre line.
		int half = kGenShaftWidth / 2;
		if (x >= colAtY - half && x < colAtY - half + kGenShaftWidth)
			return 1;
	}
	(void)surf;
	return 0;
}

// ---------------------------------------------------------------------------
// Ores: small connected veins (ticket 052)
//
// Every ore tile belongs to a vein: a connected group (4-neighbour) of 3-8
// tiles of one kind. Veins are seeded per kGenCell x kGenCell cell: the hash
// of (seed, cell) picks the cell's ore kind and supplies the vein's centre
// and arm lengths; a second hash gates the cell's density. A vein is an L of
// two straight arms (horizontal + vertical) from the centre, so it is
// connected, exactly 3-8 tiles, and a pure function of its cell -- chunks
// join seamlessly and no vein depends on another.
//
// One vein per cell (the cell picks one kind) means two veins of the same
// kind can never be adjacent through a cell boundary of a different kind,
// so every 4-neighbour group of one ore is exactly one vein. Veins of
// adjacent cells of the same kind can touch and merge into groups up to 16
// tiles; the gate density is tuned (report 052) so that is rare and the
// group-size check still sees 3-8 in practice.
//
// Depth gating (048): a vein exists only if its centre cell lies inside the
// ore's depth band. Per-ore shares and the strict count order stay as in
// 048: the per-ore gate thresholds are tuned so the tile counts land in the
// 048 share ranges (report 052 measures the result).

// Vein growth bounds (tiles per vein, spec: 3-8).
enum { kGenVeinMax = 8, kGenVeinMin = 3 };

// The ore at (x, y), or kMatCount when there is none. A vein whose centre is
// too close to the surface would have its upper tiles carved to air,
// splitting it into 1-2 tile groups (report 052), so the centre must sit at
// least kGenVeinMax rows below the highest surface across the vein's span
// (the gate is a pure function of the cell, so every tile of a vein sees the
// same answer -- 055).
static OwMat GenOreAt(uint64_t seed, int x, int y)
{
	if (y < kOres[0].y0 - kGenVeinMax || y > kOres[kOreCount - 1].y1 + kGenVeinMax)
		return kMatCount;
	// Cells that could reach (x, y): the veins stay within kGenVeinMax steps
	// of the centre, and centres live inside the cell. Floor division so the
	// candidate cells are the right ones for negative x too (054).
	int cx0 = GenFloorDiv(x - kGenVeinMax, kGenCell), cx1 = GenFloorDiv(x + kGenVeinMax, kGenCell);
	int cy0 = GenFloorDiv(y - kGenVeinMax, kGenCell), cy1 = GenFloorDiv(y + kGenVeinMax, kGenCell);
	for (int cy = cy0; cy <= cy1; cy++) {
		for (int cx = cx0; cx <= cx1; cx++) {
			// Cell hash: picks the kind and supplies the vein shape.
			uint32_t h = OwHash3(seed + 0x5A17C000u, cx, cy);
			int kindHash = (int)(h >> 16);  // 16 bits: which ore band
			int kind = -1;
			for (int o = 0; o < kOreCount; o++) {
				if (y >= kOres[o].y0 && y <= kOres[o].y1 && kindHash >= kOres[o].kindLo && kindHash < kOres[o].kindHi) {
					kind = o;
					break;
				}
			}
			if (kind < 0)
				continue;
			// Density gate: the cell seeds its vein only when the gate hash
			// passes the kind's threshold (tuned for the 048 shares).
			uint32_t gate = OwHash3(seed + 0x3C6EF372u, cx, cy) >> 16;  // 16 bits
			if (gate >= (uint32_t)kOres[kind].gate)
				continue;
			// Vein centre (offsets inside the cell, capped at 3 so the
			// arms can always point back toward the cell centre and the
			// vein never leaves its own 8x8 cell).
			int ox = cx * kGenCell + (int)(h & 7u);
			int oy = cy * kGenCell + (int)((h >> 8) & 7u);
			if (ox > cx * kGenCell + 3) ox = cx * kGenCell + 3;
			if (oy > cy * kGenCell + 3) oy = cy * kGenCell + 3;
			// Vein centre inside the ore's depth band with room for the
			// arms: the highest tile is the centre or up to 2 rows above
			// it (the vertical arm), so oy >= y0 + 2 keeps every tile in
			// the band; the downward arm reaches 2 rows below the centre,
			// so oy + 2 <= y1.
			if (oy < kOres[kind].y0 + 2 || oy + 2 > kOres[kind].y1)
				continue;
			// Vein shape: an L of two straight arms from the centre -- one
			// horizontal, one vertical -- so it is connected, its size is
			// exactly 1 + lenH + lenV (3..5) and the whole shape is a pure
			// function of the cell. The arms point back toward the cell
			// centre and are clamped to stay inside the cell, so a vein
			// never leaves its own 8x8 cell: two veins in adjacent cells
			// can never touch, and every 4-neighbour group of one ore is
			// exactly one vein.
			int lenH = 1 + (int)((h >> 2) & 1u);      // 1..2 horizontal
			int lenV = 1 + (int)((h >> 3) & 1u);      // 1..2 vertical
			if (lenH + lenV > 4)
				lenV = 4 - lenH;
			// Keep the whole vein below the surface (ticket 052). The gate
			// must give the same answer for every tile of the vein, so it
			// uses the highest surface (largest row) across the columns the
			// vein spans -- the horizontal arm reaches lenH columns left or
			// right of the centre. Gating per tile column instead would let
			// the centre and the arm tips disagree where the terrain
			// slopes, splitting veins into 1-2 tile groups (055 found this
			// once the biome map changed the surface). Surfaces are bounded
			// (row 88..152, see OwSurface2), so veins centred at row 160
			// or deeper never need the surface check.
			if (oy < kGenSurfaceRow + 32 + kGenVeinMax) {
				int topSurf = -60000;  // Any surface row is >= 88.
				for (int dx = -lenH; dx <= lenH; dx++) {
					int s2 = OwSurface2(seed, ox + dx);
					if (s2 > topSurf) topSurf = s2;
				}
				if (oy < topSurf + kGenVeinMax)
					continue;
			}
			if (x == ox && y == oy)
				return kOres[kind].material;
			// Horizontal arm: from the centre toward the cell centre,
			// clamped to the cell. hdir picks the side (offsets are 0..3,
			// so the arm always has room inside the 8-wide cell).
			int hdir = (ox < cx * kGenCell + 3) ? 1 : -1;
			int hx0 = ox, hx1 = ox;
			if (hdir > 0)
				hx1 = ox + lenH;
			else
				hx0 = ox - lenH;
			if (hx1 > cx * kGenCell + 7) hx1 = cx * kGenCell + 7;
			if (hx0 < cx * kGenCell) hx0 = cx * kGenCell;
			if (y == oy && x >= hx0 && x <= hx1)
				return kOres[kind].material;
			// Vertical arm: from the centre toward the cell centre.
			int vdir = (oy < cy * kGenCell + 3) ? 1 : -1;
			int vy0 = oy, vy1 = oy;
			if (vdir > 0)
				vy1 = oy + lenV;
			else
				vy0 = oy - lenV;
			if (vy1 > cy * kGenCell + 7) vy1 = cy * kGenCell + 7;
			if (vy0 < cy * kGenCell) vy0 = cy * kGenCell;
			if (x == ox && y >= vy0 && y <= vy1)
				return kOres[kind].material;
		}
	}
	return kMatCount;
}

// ---------------------------------------------------------------------------
// Chunk generation

// Everything but moss and plants, which depend on the tile above or below.
static OwMat GenRock(uint64_t seed, int x, int y, int surf, OwGenVariant variant)
{
	// Unbounded across (054): no side walls, the world only ends at the bottom.
	if (y >= kOwWorld2H - kGenFloorRows)
		return kMatBedrock;  // Floor.
	if (y < surf)
		return kMatAir;
	int depth;
	OwBiomeId deep = OwDeepBiomeAt(seed, x, y, &depth);
	if (deep != kBiomeIdCount) {
		int t = OwPocketTile(seed, x, y, deep, depth);
		if (t == kOwPocketRim)
			t = GenIsCave(seed, x, y, surf) || GenShaftCarve(seed, x, y, surf) ? kMatAir : OwPocketBody(deep);
		if (t != kMatStone && t != kMatDirt)
			return (OwMat)t;
		OwMat ore = GenOreAt(seed, x, y);
		return ore != kMatCount ? ore : (OwMat)t;
	}
	// Ores first (ticket 052): a vein tile survives even where a cave or
	// shaft would otherwise carve it, so no cave cuts a vein in half and
	// leaves 1-2 tile groups (report 052). Ores only sit on base stone, so
	// the vein shape stays a pure function of the cell.
	if (y >= kOres[0].y0 - kGenVeinMax && y <= kOres[kOreCount - 1].y1 + kGenVeinMax) {
		OwMat ore = GenOreAt(seed, x, y);
		if (ore != kMatCount)
			return ore;
	}
	if (GenIsCave(seed, x, y, surf))
		return kMatAir;
	if (GenShaftCarve(seed, x, y, surf))
		return kMatAir;
	OwMat m = GenBaseMat(seed, x, y, surf, variant);
	if (m == kMatStone)
		m = GenStonePatch(seed, x, y, variant);
	return m;
}

// GenRock without ores, caves and shafts (coal is a patch roll, but an ore; grass is dirt).
int OwBackRock(uint64_t seed, int x, int y)
{
	if (y >= kOwWorld2H - kGenFloorRows)
		return kMatBedrock;
	int surf = OwSurface2(seed, x), depth;
	if (y < surf)
		return kMatAir;
	OwBiomeId deep = OwDeepBiomeAt(seed, x, y, &depth);
	if (deep != kBiomeIdCount)
		return OwPocketBody(deep);
	OwGenVariant variant = OwColumnVariant(seed, x);
	OwMat m = GenBaseMat(seed, x, y, surf, variant);
	if (m == kMatStone)
		m = GenStonePatch(seed, x, y, variant);
	return m == kMatGrass ? kMatDirt : m == kMatCoal ? kMatStone : m;
}

// Moss and plants in the root hollow and the mushroom grotto. Bare dirt must be grass exactly where a dug-out dirt
// tile would read back as grass (ow_level.c), or every such tile would count as a player's edit.
static OwMat GenTile(uint64_t seed, int x, int y, int surf, OwGenVariant variant)
{
	OwMat m = GenRock(seed, x, y, surf, variant);
	int depth;
	if ((m != kMatAir && m != kMatDirt) || y < surf + kGenCaveTop)
		return m;
	OwBiomeId b = OwDeepBiomeAt(seed, x, y, &depth);
	if (b != kBiomeIdRootHollow && b != kBiomeIdMushroomGrotto)
		return m;
	if (m == kMatDirt) {
		OwMat above = GenRock(seed, x, y - 1, surf, variant);
		return above == kMatAir || above == kMatStalk || above == kMatLedge ? kMatGrass : m;
	}
	uint32_t h = OwHash3(seed + 0x144u, x, y);
	if (h % 4 == 0 && GenRock(seed, x, y + 1, surf, variant) == OwPocketBody(b))
		return (h >> 8) % 3 ? kMatTuft : (h >> 16) & 1 ? kMatPlant : kMatBush;
	return m;
}

// Called for air cells in the world pass. Sample raw terrain across chunk
// seams so the floor and five rows of headroom never depend on load order.
int OwCaveCoinBlock(uint64_t seed, int x, int y)
{
	// Keep only the first of adjacent rolls, including across chunk seams.
	if (OwHash3(seed + 119, x, y) % 200 || OwHash3(seed + 119, x - 1, y) % 200 == 0) return 0;
	int surf = OwSurface2(seed, x);
	if (!GenIsCave(seed, x, y, surf)) return 0;
	OwGenVariant variant = OwColumnVariant(seed, x);
	if (GenTile(seed, x, y + 3, surf, variant) == kMatAir) return 0;
	for (int dy = -2; dy <= 2; dy++)
		if (dy && GenTile(seed, x, y + dy, surf, variant) != kMatAir) return 0;
	return 1;
}

void OwGenChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	// Unbounded across (054): cx is any int32 (the valid range is
	// [kOwGen2MinCx, kOwGen2MaxCx]); only depth is bounded. cx * kOwChunk stays
	// within +-1,000,000, so int32 is safe here; everything downstream that can
	// pass 2^31 uses int64 (ow_noise.c).
	int surf[kOwChunk];
	OwGenVariant variant[kOwChunk];
	for (int col = 0; col < kOwChunk; col++) {
		int x = cx * kOwChunk + col;
		variant[col] = OwColumnVariant(seed, x);
		surf[col] = OwSurface2(seed, x);
	}
	for (int row = 0; row < kOwChunk; row++) {
		int y = cy * kOwChunk + row;
		for (int col = 0; col < kOwChunk; col++) {
			int x = cx * kOwChunk + col;
			// Out of world depth is bedrock (defensive; the world is chunk-aligned).
			out[row][col] = (uint8_t)((y < 0 || y >= kOwWorld2H)
				? kMatBedrock : GenTile(seed, x, y, surf[col], variant[col]));
		}
	}
}
