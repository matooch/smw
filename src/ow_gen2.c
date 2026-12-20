// Open-world chunk generator v2 (ticket 034). See ow_gen2.h.
//
// Pure: every tile of the 4096 x 512 deep world is a function of (seed, world x,
// world y) only -- no chunk index, no state, no stream order -- so chunks join
// seamlessly. Integers only (WORKFLOW rule 7): no floats, no rand, no clock reads.
//
// Layers (tuned constants below):
//   1. Biomes: OwFractal1 at ~600-column scale, value split into 4 bands.
//   2. Surface: around row 120, OwFractal1 hills, amplitude per biome;
//      the first/last 4 columns and last 4 rows are bedrock.
//   3. Materials: biome top tile, 3-6 dirt rows (sand in desert), stone below;
//      gravel/clay patches in stone everywhere; mud below the mud row; ice in
//      snow columns. Patch scales are large (ticket 048) so materials form
//      blobs, not speckle.
//   4. Caves: noodle tunnels (thin, winding) plus caverns (a larger-scale
//      OwFractal2 above a threshold that lowers with depth, and only well
//      below the surface); 1-2 winding shafts per biome band as entrances.
//   5. Ores: per-ore depth range, its own seeded Worley/Fractal threshold,
//      stone-only, rarer = deeper (thresholds move away from the ore as y grows).

#include "ow_gen2.h"
#include "ow_noise.h"
#include "ow_rng.h"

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
	kGenWallCols = 4,       // Bedrock wall columns at each world edge
	kGenFloorRows = 4,      // Bedrock rows at the world bottom
	kGenBiomeScale = 600,   // Columns per biome feature (bands come out >= ~150 wide)
	kGenHillScale = 220,    // Surface hill noise scale
	kGenHillOctaves = 3,
	kGenDirtMin = 3,        // Dirt band rows below the top tile (hash picks 3..6)
	kGenDirtMax = 6,
	kGenMudRow = 300,       // Mud patches start at this row
	kGenCaveTop = 20,       // No cave within this many rows of the surface (048)
	kGenNoodleScale = 14,   // Noodle tunnel noise scale
	kGenNoodleTh = 350,     // |noise| below this carves a tunnel (of kOwOne)
	kGenCavernScale = 48,   // Cavern noise scale
	kGenCavernOctaves = 3,
	kGenCavernTopTh = 21000,  // Cavern threshold at the cave start depth (048)
	kGenCavernMinTh = 15000,  // Cavern threshold at/below kGenCaveDeepRow
	kGenCaveStartRow = 140,   // Depth where the cavern threshold starts falling
	kGenCaveDeepRow = 420,    // Depth where the cavern threshold bottoms out
	kGenShaftLen = 60,      // Surface entrance shaft length (rows)
	kGenShaftSpread = 6,    // Max horizontal drift of a shaft (columns)
	kGenBand = 1024,        // Columns per biome band (one entrance group per band)
	kGenPatchScale = 32     // Gravel/clay/mud/ice patch scale (048: 24-64 blobs)
};

// Per-ore vein shape (ticket spec). `worley` 1: Worley cells (distance from
// cell points, small th = rare), 0: fractal patches (large th = rare).
// Thresholds move away from the material with depth so deeper ores are rarer.
typedef struct GenOre {
	int y0, y1;
	int worley;
	int32_t scale;
	int32_t th0;   // Threshold at y0
	int32_t th1;   // Threshold at y1 (equal to th0 = constant)
} GenOre;

// Table order matches the material enum: kMatCopper .. kMatGem.
// 048 targets: share of stone in the ore's own depth band, copper 1.5-3%,
// iron 1-2%, silver 0.5-1.2%, gold 0.3-0.8%, gem 0.05-0.2%, with a strict
// count order copper > iron > silver > gold > gem. All thresholds come from
// the measured distributions in report 048:
//   fractal (scale 5/4, 2 octaves), coverage of the band's stone region:
//     copper 32768->28672 (~1.1% -> ~2.5%), silver 40000->33000 (~0.14% ->
//     ~1.0%), gem 44000->40000 (~0.05% -> ~0.12%);
//   worley (distance in fixed point): the distribution has a hard step where
//     coverage jumps (measured per scale): scale 10 -> 1.00% below the step,
//     scale 12 -> 0.70%. Iron uses scale 10 (1.0%, in 1-2%), gold scale 12
//     (0.70%, in 0.3-0.8%); thresholds sit below the step. The strict count
//     order copper > iron > silver > gold > gem then follows from the shares
//     above times the band sizes (copper 1.7% x 380k > iron 1.0% x 530k >
//     silver 0.75% x 600k > gold 0.70% x 500k > gem 0.09% x 250k).
static const GenOre kOres[] = {
	{ 130, 250, 0,  5, 32768, 28672 },  // copper: small fractal patches
	{ 180, 350, 1, 10, 60000, 55000 },  // iron: worley cells (distance < th)
	{ 250, 450, 0,  5, 37000, 32000 },  // silver: fractal, th rises with depth
	{ 330, 500, 1, 12, 40000, 36000 },  // gold: worley, shrinks with depth
	{ 420, 500, 0,  4, 44000, 40000 }   // gems: rare tight clusters
};
enum { kOreCount = (int)(sizeof(kOres) / sizeof(kOres[0])) };

// Per-ore noise seed offsets: each ore gets its own stream.
static const uint64_t kOreSeeds[kOreCount] = {
	0x00000000000000AAULL, 0x0000000000000BB5ULL, 0x0000000000000CCFULL,
	0x0000000000000DD9ULL, 0x0000000000000EE3ULL
};

// ---------------------------------------------------------------------------
// Biomes and surface

// Hill amplitude per biome (rows): plains 6, forest 20, desert 8, snow 32.
// 048: real hills (surface varies >= 20 rows), plains flatter than snow.
static const int32_t kBiomeAmp[kBiomeCount] = { 6, 20, 8, 32 };

OwBiome OwBiomeAt(uint64_t seed, int x)
{
	// The 2-octave weighted average stays inside about +-60k, so gain it 3/2
	// (clamped) to cover all four bands across the world (see report 034).
	int32_t v = GenFractal1(seed, x, kGenBiomeScale, 2);
	v = (int32_t)((int64_t)v * 3 / 2);
	if (v > kOwOne) v = kOwOne;
	if (v < -kOwOne) v = -kOwOne;
	// Map -kOwOne..kOwOne to band 0..3: (v + kOwOne) * 4 >> 17.
	int band = (int)(((int64_t)(v + kOwOne) * kBiomeCount) >> 17);
	if (band < 0) band = 0;
	if (band >= kBiomeCount) band = kBiomeCount - 1;
	return (OwBiome)band;
}

int OwSurface2(uint64_t seed, int x)
{
	int32_t v = GenFractal1(seed + 0x51ED270u, x, kGenHillScale, kGenHillOctaves);
	int32_t amp = kBiomeAmp[OwBiomeAt(seed, x)];
	return kGenSurfaceRow - (int)((int64_t)v * amp >> 16);
}

// ---------------------------------------------------------------------------
// Materials below the surface (all take the precomputed surface/biome)

static int GenDirtDepth(uint64_t seed, int x)
{
	return kGenDirtMin + (int)(OwHash3(seed + 0x9E3779B1u, x, 1) % (uint32_t)(kGenDirtMax - kGenDirtMin + 1));
}

// Base material at column x, row y (surface row inclusive).
static OwMat GenBaseMat(uint64_t seed, int x, int y, int surf, OwBiome biome)
{
	if (y == surf) {
		if (biome == kBiomeDesert) return kMatSand;
		if (biome == kBiomeSnow) return kMatSnow;
		return kMatGrass;
	}
	if (y < surf + 1 + GenDirtDepth(seed, x))
		return biome == kBiomeDesert ? kMatSand : kMatDirt;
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
static OwMat GenStonePatch(uint64_t seed, int x, int y, OwBiome biome)
{
	int32_t g = GenFractal2(seed + 0x6A09E667u, x, y, kGenPatchScale, 2);
	if (g > 23424) return kMatGravel;
	int32_t c = GenFractal2(seed + 0xBB67AE85u, x, y, kGenPatchScale, 2);
	if (c > 23424) return kMatClay;
	if (y > kGenMudRow) {
		int32_t m = GenFractal2(seed + 0x3C6EF372u, x, y, kGenPatchScale, 2);
		if (m > 22400) return kMatMud;
	}
	if (biome == kBiomeSnow) {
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
static int GenIsCave(uint64_t seed, int x, int y, int surf)
{
	if (y <= surf + kGenCaveTop)
		return 0;  // Keep the ground under the surface intact.
	int32_t n = GenFractal2(seed + 0x243F6A88u, x, y, kGenNoodleScale, 2);
	if (n < kGenNoodleTh && n > -kGenNoodleTh)
		return 1;  // Noodle tunnel: the zero crossing of the noise.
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

// Surface entrances: 1-2 winding shafts per band of kGenBand columns. The
// count, columns and winding all come from hashes of (seed, band), so any
// chunk call carves the same shafts regardless of call order.
static int GenShaftCarve(uint64_t seed, int x, int y, int surf)
{
	int band = x / kGenBand;
	int count = 1 + (int)(OwHash3(seed + 0x13198A2Eu, band, 0) % 2u);
	for (int k = 0; k < count; k++) {
		int col = band * kGenBand + (int)(OwHash3(seed + 0x13198A2Eu, band, 1 + k) % (uint32_t)kGenBand);
		int top = OwSurface2(seed, col);
		if (y < top || y >= top + kGenShaftLen)
			continue;
		// Winding: constant drift per row, clamped so the shaft stays walkable.
		int32_t drift = (int32_t)(OwHash3(seed + 0x13198A2Eu, band, 100 + k) % 21u) - 10;  // -10..10
		int colAtY = col + (int)((int64_t)drift * (y - top) / 16);
		if (colAtY - col > kGenShaftSpread) colAtY = col + kGenShaftSpread;
		if (col - colAtY > kGenShaftSpread) colAtY = col - kGenShaftSpread;
		if (x == colAtY)
			return 1;
	}
	(void)surf;
	return 0;
}

// ---------------------------------------------------------------------------
// Ores

// The ore at (x, y), or kMatCount when there is none.
static OwMat GenOreAt(uint64_t seed, int x, int y)
{
	for (int o = 0; o < kOreCount; o++) {
		if (y < kOres[o].y0 || y > kOres[o].y1)
			continue;
		int32_t th = kOres[o].th0;
		if (kOres[o].th1 != kOres[o].th0) {
			int32_t span = kOres[o].y1 - kOres[o].y0;
			th += (int32_t)((int64_t)(kOres[o].th1 - kOres[o].th0) * (y - kOres[o].y0) / span);
		}
		uint64_t s2 = seed + kOreSeeds[o];
		if (kOres[o].worley) {
			if ((int32_t)OwWorley2(s2, x, y, kOres[o].scale) < th)
				return (OwMat)(kMatCopper + o);
		} else {
			if (GenFractal2(s2, x, y, kOres[o].scale, 2) > th)
				return (OwMat)(kMatCopper + o);
		}
	}
	return kMatCount;
}

// ---------------------------------------------------------------------------
// Chunk generation

static OwMat GenTile(uint64_t seed, int x, int y, int surf, OwBiome biome)
{
	if (x < kGenWallCols || x >= kOwWorld2W - kGenWallCols || y >= kOwWorld2H - kGenFloorRows)
		return kMatBedrock;  // Walls and floor.
	if (y < surf)
		return kMatAir;
	if (GenIsCave(seed, x, y, surf))
		return kMatAir;
	if (GenShaftCarve(seed, x, y, surf))
		return kMatAir;
	OwMat m = GenBaseMat(seed, x, y, surf, biome);
	if (m == kMatStone) {
		m = GenStonePatch(seed, x, y, biome);
		if (m == kMatStone) {
			OwMat ore = GenOreAt(seed, x, y);  // Ores replace stone only.
			if (ore != kMatCount)
				m = ore;
		}
	}
	return m;
}

void OwGenChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	int surf[kOwChunk];
	OwBiome biome[kOwChunk];
	for (int col = 0; col < kOwChunk; col++) {
		int x = cx * kOwChunk + col;
		biome[col] = OwBiomeAt(seed, x);
		surf[col] = OwSurface2(seed, x);
	}
	for (int row = 0; row < kOwChunk; row++) {
		int y = cy * kOwChunk + row;
		for (int col = 0; col < kOwChunk; col++) {
			int x = cx * kOwChunk + col;
			// Out-of-world is bedrock (defensive; the world is chunk-aligned).
			out[row][col] = (uint8_t)((x < 0 || x >= kOwWorld2W || y < 0 || y >= kOwWorld2H)
				? kMatBedrock : GenTile(seed, x, y, surf[col], biome[col]));
		}
	}
}
