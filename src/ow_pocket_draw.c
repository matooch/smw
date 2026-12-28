// Original art in code for the underground biomes (ticket 144). See ow_pocket_draw.h.
#include "ow_pocket_draw.h"
#include <stdbool.h>

#define RGB(r, g, b) (0x8000 | (r) | (g) << 5 | (b) << 10)  // 5 bits a channel.

int OwPocketLook(OwBiomeId b, int id)
{
	if (id == kMatLedge)
		return b == kBiomeIdMushroomGrotto ? kLookMushroomCap : b == kBiomeIdRootHollow ? kLookRootLedge : kLookPlank;
	if (b == kBiomeIdCount || b == kBiomeIdLavaLayer)
		return b == kBiomeIdLavaLayer && id == kMatStone ? kMatEnd + (kBiomeIdLavaLayer - kBiomeIdLavaLayer) : id;
	if (id == kMatStalk)
		return b == kBiomeIdMushroomGrotto ? kLookStem : b == kBiomeIdRootHollow ? kLookRoot : kLookPost;
	// Only the biome's own rock is reskinned: ores, and most placed blocks, keep their looks (QUESTIONS G13).
	bool body = b == kBiomeIdRootHollow ? id == kMatDirt || id == kMatGrass : id == kMatStone;
	return body ? kMatEnd + (b - kBiomeIdLavaLayer) : id;
}

static uint32_t Hash(int x, int y)
{
	uint32_t h = (uint32_t)x * 0x1f123bb5u ^ (uint32_t)y * 0x5f356495u;
	h = (h ^ (h >> 16)) * 0x7feb352du;
	return h ^ (h >> 15);
}

// A wave of height 0..3 that travels along x.
static int Ripple(int x)
{
	static const uint8_t wave[16] = {1, 1, 2, 2, 3, 3, 3, 2, 2, 1, 1, 0, 0, 0, 0, 1};
	return wave[x & 15];
}

static uint16_t Liquid(int id, bool surface, int wx, int wy, uint32_t clock)
{
	static const uint16_t water[4] = {RGB(29, 31, 31), RGB(12, 23, 31), RGB(4, 11, 24), RGB(7, 16, 28)};
	static const uint16_t lava[4] = {RGB(31, 31, 18), RGB(31, 22, 4), RGB(27, 7, 2), RGB(31, 14, 2)};
	const uint16_t *c = id == kMatWater ? water : lava;
	int t = (int)(clock >> (id == kMatWater ? 3 : 4));
	int row = (wy & 15) - (surface ? 1 + Ripple(wx + t) : -16);
	if (row < 0)
		return 0;
	if (row < 3)
		return c[row ? 1 : 0];
	// Slow bands of light under the surface.
	return c[(wy + Ripple(wx - t) + Ripple((wx >> 1) + t)) % 11 < 2 ? 3 : 2];
}

static uint16_t Ledge(int id, int x, int y, bool left, bool right)
{
	// x from the open end, for the rounded or sawn edges.
	int end = left && right ? (x < 15 - x ? x : 15 - x) : left ? x : right ? 15 - x : 15;
	if (id == kLookPlank) {
		if (y > 5 || end < 1)
			return 0;
		return y == 0 ? RGB(27, 20, 11) : y == 5 ? RGB(8, 4, 3) : x == 7 ? RGB(10, 6, 4) : y == 3 ? RGB(17, 11, 6) : RGB(22, 14, 7);
	}
	if (id == kLookRootLedge) {
		int bottom = 4 + ((x * 5 >> 3) & 1) - (end < 3 ? 3 - end : 0);
		if (y > bottom)
			return 0;
		return y == 0 ? RGB(14, 20, 5) : y == bottom ? RGB(7, 4, 3) : y == 1 ? RGB(19, 13, 8) : RGB(14, 9, 5);
	}
	static const uint8_t curve[8] = {5, 3, 2, 1, 1, 0, 0, 0};
	int top = end < 8 ? curve[end] : 0, bottom = end < 1 ? 8 : 10;
	if (y < top || y > bottom)
		return 0;
	if (y == top || y == bottom || end < 1)
		return RGB(9, 2, 8);
	if (y >= 8)
		return RGB(30, 25, 21);
	int dx = (x & 7) - 3, dy = y - 4;
	return x > 7 && dx * dx + dy * dy < 7 ? RGB(31, 28, 26) : y == top + 1 ? RGB(31, 17, 19) : RGB(26, 6, 12);
}

// Four grey points standing on the cell's floor: light on the left, a dark outline.
static uint16_t Spikes(int x, int y)
{
	int i = x & 3;
	if (y < 5)
		return 0;
	uint16_t dark = RGB(4, 4, 7), light = RGB(30, 31, 31), grey = RGB(17, 18, 21);
	if (y == 5)
		return i == 1 ? dark : 0;
	if (y == 15)
		return dark;
	if (y < 9)
		return i == 1 ? light : i < 3 ? dark : 0;
	if (y < 12)
		return i == 1 ? light : i == 2 ? grey : dark;
	return i == 0 ? light : i == 3 ? dark : grey;
}

static uint16_t Stalk(int id, int x, int wy)
{
	if (id == kLookPost) {
		if (x < 5 || x > 10)
			return 0;
		return x == 5 || x == 10 ? RGB(6, 3, 3) : (wy & 31) == 9 ? RGB(9, 5, 3) : x == 6 ? RGB(20, 13, 7) : RGB(14, 8, 5);
	}
	if (id == kLookStem) {
		if (x < 4 || x > 11)
			return 0;
		return x == 4 || x == 11 ? RGB(13, 8, 11) : x < 7 ? RGB(31, 28, 24) : (Hash(x, wy >> 2) & 7) ? RGB(26, 21, 19) : RGB(21, 15, 16);
	}
	int bend = Ripple(wy >> 1);  // A root that wanders as it hangs.
	x -= bend;
	if (x < 4 || x > 9)
		return 0;
	return x == 4 || x == 9 ? RGB(6, 4, 3) : x == 5 ? RGB(20, 14, 8) : (wy + x * 3) % 13 ? RGB(14, 9, 5) : RGB(9, 6, 4);
}

int OwPocketDrawRun(OwTerrainCellFn cell, int wx, int wy, int n, uint32_t clock, uint16_t *out)
{
	int tx = wx >> 4, ty = wy >> 4, id = cell(tx, ty);
	if (OwLiquid(id)) {
		int above = cell(tx, ty - 1);
		bool surface = above != id && (above == kMatAir || OwFoliage(above) || above >= kLookPost);
		for (int i = 0; i < n; i++)
			out[i] = Liquid(id, surface, wx + i, wy, clock);
	} else if (id >= kLookPlank && id <= kLookRootLedge) {
		bool left = cell(tx - 1, ty) != id, right = cell(tx + 1, ty) != id, stalk = cell(tx, ty + 1) >= kLookPost && cell(tx, ty + 1) <= kLookRoot;
		for (int i = 0; i < n; i++) {
			out[i] = Ledge(id, (wx & 15) + i, wy & 15, left, right);
			if (!out[i] && stalk)
				out[i] = Stalk(cell(tx, ty + 1), (wx & 15) + i, wy);
		}
	} else if (id == kMatSpikes) {
		for (int i = 0; i < n; i++)
			out[i] = Spikes((wx & 15) + i, wy & 15);
	} else if (id >= kLookPost && id <= kLookRoot) {
		for (int i = 0; i < n; i++)
			out[i] = Stalk(id, (wx & 15) + i, wy);
	} else {
		return 0;
	}
	return 1;
}

uint16_t OwPocketBackdrop(OwBiomeId b, int x, int y)
{
	int d = ((x >> 1) ^ (y >> 1)) & 1 ? 2 : -2;
	switch (b) {
	case kBiomeIdRootHollow:  // Fibres.
		d = Hash((x + Ripple(y >> 2)) >> 2, y >> 5) % 5 ? 0 : 3;
		return RGB(9 + d, 6 + d, 4 + d / 2);
	case kBiomeIdMushroomGrotto:  // Glowing spores.
		d = Hash(x >> 2, y >> 2) % 41 ? 0 : 6;
		return RGB(9 + d, 5 + d, 14 + d);
	case kBiomeIdFloodedMaze:  // Facets.
		d = ((x + y) & 31) < 2 || ((x - 2 * y) & 63) < 3 ? 3 : 0;
		return RGB(3 + d, 10 + d, 15 + d);
	case kBiomeIdGhostCellar:  // Boards.
		d = (y & 15) == 0 || ((x + (y >> 4) * 37) & 63) == 0 ? -4 : (y & 15) == 1 ? 2 : 0;
		return RGB(9 + d, 7 + d, 12 + d);
	case kBiomeIdCastleRuins:  // Bricks.
		d = (y & 7) == 0 || ((x + (y & 8)) & 15) == 0 ? -4 : 0;
		return RGB(9 + d, 8 + d, 9 + d);
	case kBiomeIdLavaCave:
	case kBiomeIdLavaLayer:  // Embers.
		d = Hash(x >> 2, y >> 2) % 5 ? 0 : 2;
		return RGB(10 + 2 * d, 3 + d, 4);
	default:
		return RGB(14 + d, 12 + d, 18 + d);  // Ticket 118's cave checker.
	}
}

// Which lump a pixel is in: the nearest of one scattered point in every 8 pixel square, flattened. A lattice of squares
// read as masonry.
static uint32_t Lump(int x, int y)
{
	uint32_t best = 0;
	int near = 1 << 30;
	for (int cy = (y >> 3) - 1; cy <= (y >> 3) + 1; cy++)
		for (int cx = (x >> 3) - 1; cx <= (x >> 3) + 1; cx++) {
			uint32_t h = Hash(cx & 31, cy & 31);  // Wraps with the 256 pixel pattern.
			int dx = x - (cx * 8 + (int)(h & 7)), dy = y - (cy * 8 + (int)(h >> 8 & 7)), d = dx * dx + 2 * dy * dy;
			if (d < near)
				near = d, best = h;
		}
	return best;
}

// 0 dark, 1 middle, 2 light. Worked out once: a screenful of nearest points every frame is too slow.
static int Tone(int x, int y)
{
	static uint8_t tones[256][256];
	static bool made;
	if (!made) {
		for (int j = 0; j < 256; j++)
			for (int i = 0; i < 256; i++) {
				uint32_t lump = Lump(i, j);
				tones[j][i] = lump != Lump(i, j + 1) ? 0 : (lump >> 16) % 3 ? 1 : 2;
			}
		made = true;
	}
	return tones[y & 255][x & 255];
}

uint16_t OwRockBackdrop(int rock, int wx, int wy)
{
	// Dark, middle, light: the hue of the block in front at about 45% of its brightness.
	static const uint16_t dirt[3] = {RGB(6, 4, 2), RGB(8, 5, 3), RGB(9, 6, 3)};
	static const uint16_t stone[3] = {RGB(6, 6, 7), RGB(8, 8, 9), RGB(9, 9, 10)};
	static const uint16_t sand[3] = {RGB(10, 8, 4), RGB(12, 10, 5), RGB(14, 12, 6)};
	static const uint16_t clay[3] = {RGB(8, 5, 3), RGB(10, 6, 4), RGB(12, 7, 5)};
	static const uint16_t gravel[3] = {RGB(7, 6, 5), RGB(9, 8, 7), RGB(10, 9, 8)};
	static const uint16_t mud[3] = {RGB(4, 3, 2), RGB(6, 4, 3), RGB(7, 5, 3)};
	static const uint16_t snow[3] = {RGB(10, 11, 13), RGB(13, 14, 16), RGB(15, 16, 18)};
	static const uint16_t ice[3] = {RGB(6, 10, 13), RGB(9, 13, 15), RGB(11, 15, 17)};
	const uint16_t *c = rock == kMatDirt ? dirt : rock == kMatSand ? sand : rock == kMatClay ? clay :
		rock == kMatGravel ? gravel : rock == kMatMud ? mud : rock == kMatSnow ? snow : rock == kMatIce ? ice : stone;
	return c[Tone(wx, wy)];
}

void OwRockEdge(int wx, int wy, int *sx, int *sy)
{
	*sx = wx + (int)(Hash(wx >> 3, wy >> 2) % 7) - 3;
	*sy = wy + (int)((Hash(wx >> 2, wy >> 3) >> 8) % 7) - 3;
}
