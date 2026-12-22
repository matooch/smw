// Shapes of the underground biomes (ticket 144). See ow_pocket.h.
//
// u, v are the tile's column and row in its 80 x 60 pocket cell. The first kRim tiles in from a pocket's ragged edge
// still take the ordinary caves, so tunnels run into it; beside a liquid that rim is solid instead, because liquids
// do not flow and must be generated inside a closed basin (tests/ow_pocket_test.c checks every liquid tile).
// Platforms are at most 4 rows apart, which small Mario clears from a standing jump.
#include "ow_pocket.h"
#include "ow_noise.h"
#include "ow_rng.h"
#include <stdbool.h>
#include <stdlib.h>

enum {
	kRim = 3,
	kWaterRow = 14,      // Flooded maze: first water row of the cell; air above it.
	kLavaRow = 42,       // Lava cave: first lava row of the cell.
	kLavaSea = 494       // Lava layer: first lava row of the world.
};

// 1D noise as 0..range-1.
static int Wave(uint64_t seed, int lane, int x, int scale, int range)
{
	int n = (int)(((int64_t)OwValue1(seed + 0x144000u + (uint64_t)lane, x, scale) + kOwOne) * range >> 17);
	return n < range ? n : range - 1;
}

static uint32_t Roll(uint64_t seed, int lane, int a, int b) { return OwHash3(seed + 0x144100u + (uint64_t)lane, a, b); }

static int FloorDiv(int n, int d) { return n / d - (n % d < 0); }

static int Average2(uint64_t seed, int lane, int x, int y, int scale)
{
	return (2 * OwGrad2(seed + 0x144200u + (uint64_t)lane, x, y, scale) +
		OwGrad2(seed + 0x144300u + (uint64_t)lane, x, y, scale / 2)) / 3;
}

// Rounded earth chambers; roots hang through them with short side roots to climb.
static int RootHollow(uint64_t seed, int x, int y, int v)
{
	int tunnel = 26 + Wave(seed, 0, x, 18, 12);
	if (Average2(seed, 1, x, y, 24) < -3500 && abs(v - tunnel) > 3)
		return kMatDirt;
	int k = FloorDiv(x, 9), d = x - k * 9 - 4;
	if (Roll(seed, 2, k, FloorDiv(y, kOwBiomePocketH)) % 4 == 0)
		return kMatAir;
	if (!d)
		return kMatStalk;
	int step = v / 4;
	return v % 4 == 2 && abs(d) <= 3 && (d > 0) == ((step + k) & 1) ? kMatLedge : kMatAir;
}

// One open cavern of giant mushrooms whose caps climb and descend like stairs.
static int MushroomGrotto(uint64_t seed, int x, int u, int v)
{
	int floor = 46 + Wave(seed, 4, x, 15, 5);
	if (v < 5 + Wave(seed, 3, x, 14, 7) || v >= floor)
		return kMatStone;
	int cell = x - u, k = u / 9, d = u - k * 9 - 4;
	uint32_t h = Roll(seed, 5, cell, k);
	int t = (int)((k + Roll(seed, 6, cell, 0)) % 14);
	int cap = 43 - 4 * (t < 7 ? t : 14 - t);
	if (v == cap && abs(d) <= 2 + (int)(h & 1))
		return kMatLedge;
	return !d && v > cap ? kMatStalk : kMatAir;
}

static bool MazeOpenUp(uint64_t seed, int i, int j)
{
	uint32_t h = Roll(seed, 9, i, j);
	return !(h & 1) || (h >> 16) % 4 == 0;
}

// About one maze room in four keeps a row of air under its closed ceiling.
static bool AirBell(uint64_t seed, int i, int j)
{
	return j > 0 && !MazeOpenUp(seed, i, j) && Roll(seed, 24, i, j) % 3;
}

// A binary-tree maze (every cell opens right or up) with a quarter of the other walls knocked through, under a lake.
// Ice crystals stand at the corners of the walls.
static int FloodedMaze(uint64_t seed, int x, int u, int v)
{
	if (v < kWaterRow)
		return v < 5 + Wave(seed, 7, x, 13, 5) ? kMatStone : kMatAir;
	int cell = x - u, i = u / 6, j = (v - kWaterRow) / 6, mu = u % 6, mv = (v - kWaterRow) % 6;
	int open;
	if (mu < 3 && mv < 3) {
		if (mv == 0 && AirBell(seed, cell + i, j))
			return kMatAir;
		open = 1;
	} else if (mu >= 3 && mv >= 3) {
		return Roll(seed, 8, cell + i, j) % 3 ? kMatStone : kMatIce;
	} else if (mu >= 3) {
		uint32_t h = Roll(seed, 9, cell + i, j);
		open = ((h & 1) || (h >> 8) % 4 == 0) &&
			(mv || (!AirBell(seed, cell + i, j) && !AirBell(seed, cell + i + 1, j)));  // A lintel holds the bell in.
	} else {
		open = MazeOpenUp(seed, cell + i, j + 1);
	}
	return open ? kMatWater : kMatStone;
}

// Tiers of wooden walkways on posts, 5 rows apart, with steps, between brick walls with doorways.
static int GhostCellar(uint64_t seed, int x, int u, int v)
{
	if (v < 5 || v >= 54)
		return kMatStone;
	int cell = x - u, tier = (v - 5) / 5, row = (v - 5) % 5;
	if (u % 26 < 2)
		return row < 4 && Roll(seed, 10, cell + u / 26, tier) % 3 ? kMatAir : kMatStone;
	if (row == 4)
		return Roll(seed, 11, cell + u / 7, tier) % 4 ? kMatLedge : u % 13 == 7 ? kMatStalk : kMatAir;
	if (row == 2 && u % 26 < 5)
		return kMatLedge;  // A step beside each wall: the tiers are too far apart for a standing jump.
	return u % 13 == 7 ? kMatStalk : kMatAir;
}

// Masonry rooms 18 x 12 with doorways, stairwells and lava pits; age has eaten holes in the dry ones.
static int CastleRuins(uint64_t seed, int x, int y, int u, int v, int depth)
{
	int cell = x - u, k = (u + 4) / 18, j = v / 12, ru = (u + 4) % 18, rv = v % 12;
	int kind = (int)(Roll(seed, 12, cell + k, j) % 3);  // 0 stairwell down, 1 lava pit, 2 plain.
	if (kind == 0 && j < 4 && rv >= 9 && ru >= 8 && ru < 12)
		return rv == 9 && ru < 10 ? kMatLedge : kMatAir;
	if (kind == 1 && (rv == 9 || rv == 10) && ru >= 7 && ru < 12)
		return depth > kRim + 2 ? kMatLava : kMatStone;  // The pit's own walls, where the rim cuts through it.
	bool wall = ru < 2 && (rv > 8 || rv < 5 || Roll(seed, 13, cell + k, j) % 4 == 0);
	if (rv >= 9 || wall)
		return kind != 1 && Average2(seed, 14, x, y, 10) > 17000 ? kMatAir : kMatStone;
	// Steps up to the stairwell of the room above.
	if (j && Roll(seed, 12, cell + k, j - 1) % 3 == 0 && ((rv == 5 && ru >= 5 && ru < 8) || (rv == 1 && ru >= 8 && ru < 11)))
		return kMatLedge;
	return kMatAir;
}

// Rock hanging from the ceiling: a spike every `pitch` columns, wide at the top.
static bool Spike(uint64_t seed, int lane, int x, int y, int ceiling, int pitch)
{
	int k = FloorDiv(x, pitch);
	return y < ceiling + (int)(Roll(seed, lane, k, FloorDiv(y, 64)) % 10) - 3 * abs(x - k * pitch - pitch / 2);
}

static int LavaCave(uint64_t seed, int x, int u, int v)
{
	int cell = x - u, k = u / 8;
	if (Spike(seed, 15, x, v, 5 + Wave(seed, 16, x, 12, 9), 7) || v >= 34 + Wave(seed, 17, x, 13, 20))
		return kMatStone;
	if (abs(u - k * 8 - 4) <= 1 && v >= kLavaRow - 1 - (int)(Roll(seed, 18, cell, k) % 2))
		return kMatStone;  // Stepping stones across the lake, 5 apart: a running jump.
	return v >= kLavaRow ? kMatLava : kMatAir;
}

// The bottom of the world: one long cavern over a lava sea, with shores, stepping stones and hanging rock.
static int LavaLayer(uint64_t seed, int x, int y)
{
	int ceiling = 456 + Wave(seed, 19, x, 23, 10);
	if (y < ceiling)
		return kOwPocketRim;
	int k = FloorDiv(x, 9);
	if (Spike(seed, 20, x, y, ceiling, 8) || y >= 483 + Wave(seed, 21, x, 19, 23) || Average2(seed, 22, x, y, 22) > 21000)
		return kMatStone;
	if (x - k * 9 >= 5 && y >= kLavaSea - 1 - (int)(Roll(seed, 23, k, 0) % 2))
		return kMatStone;
	return y >= kLavaSea ? kMatLava : kMatAir;
}

int OwPocketTile(uint64_t seed, int x, int y, OwBiomeId b, int depth)
{
	if (b == kBiomeIdLavaLayer)
		return LavaLayer(seed, x, y);
	int cx, cy;
	OwPocketCell(x, y, &cx, &cy);
	int u = x - cx * kOwBiomePocketW, v = y - cy * kOwBiomePocketH;
	// Vary the shapes by depth too: two pockets in one column of cells must not repeat.
	seed += (uint64_t)cy << 32;
	if (depth <= kRim)
		return (b == kBiomeIdFloodedMaze && v >= kWaterRow - 1) || (b == kBiomeIdLavaCave && v >= kLavaRow - 1)
			? kMatStone : kOwPocketRim;
	switch (b) {
	case kBiomeIdRootHollow: return RootHollow(seed, x, y, v);
	case kBiomeIdMushroomGrotto: return MushroomGrotto(seed, x, u, v);
	case kBiomeIdFloodedMaze: return FloodedMaze(seed, x, u, v);
	case kBiomeIdGhostCellar: return GhostCellar(seed, x, u, v);
	case kBiomeIdCastleRuins: return CastleRuins(seed, x, y, u, v, depth);
	case kBiomeIdLavaCave: return LavaCave(seed, x, u, v);
	default: return kOwPocketRim;
	}
}
