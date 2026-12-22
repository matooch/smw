#include "ow_village.h"
#include "ow_decor.h"
#include "ow_rng.h"
#include <string.h>

OwVillage OwVillageAt(uint64_t seed, int x)
{
	OwVillage v = {0};
	int n = OwVillageSite(seed, x, &v.left);
	if (!n) return v;
	int left = v.left;
	v.right = left + OwVillageWidth(n) - 1;
	int center = left + OwVillageWidth(n) / 2;
	v.floor = OwSurface2(seed, center);
	v.count = n;
	for (int i = 0; i < n; i++) {
		uint32_t r = OwHash3(seed + 110, center, i + 1);
		int w = 7 + r % 5;
		int a = left + 1 + kOwHousePitch * i + (kOwHousePitch - w) / 2;
		v.houses[i] = (OwHouse){a, a + w - 1, v.floor - 4 - (int)((r >> 8) % 4)};
	}
	return v;
}

// One search per band. Keep a window of separation even across band edges.
// Probe the full hut span in the large-cavern field before levelling the site.
enum { kBand = 3000, kHutPitch = 9 };

static OwVillage OutpostSite(uint64_t seed, int band)
{
	uint32_t h = OwHash3(seed + 116, band, 0);
	int n = 1 + h % 3, width = n * kHutPitch + 2;
	for (int i = 1; i <= 1024; i++) {
		uint32_t r = OwHash3(seed + 116, band, i);
		int64_t start = (int64_t)band * kBand + 300 + r % 2300;
		if (start < INT32_MIN || start > INT32_MAX - width) continue;
		int left = (int)start;
		int floor = 210 + (r >> 16) % 280;
		int x;
		for (x = 0; x < width; x += 3)
			if (!OwCavern(seed, left + x, floor - 4) ||
			    !OwCavern(seed, left + x, floor - 7) ||
			    !OwCavern(seed, left + x, floor - 1)) break;
		int depth;  // Not in an underground biome (ticket 144): its huts would stand in a lake or a maze.
		for (int i = 0; x >= width && i <= width; i += 4)
			if (OwDeepBiomeAt(seed, left + i, floor - 9, &depth) != kBiomeIdCount ||
			    OwDeepBiomeAt(seed, left + i, floor + 3, &depth) != kBiomeIdCount) x = 0;
		// Settlement records (claims, raids, dialogue) are keyed by left.
		if (x < width || OwVillageAt(seed, left).count) continue;
		OwVillage v = {left, left + width - 1, floor, n, {{0}}};
		for (int j = 0; j < n; j++) {
			int a = left + 2 + j * kHutPitch;
			v.houses[j] = (OwHouse){a, a + 5, floor - 4};
		}
		return v;
	}
	return (OwVillage){0};
}

// Memoize only pure generation results, as in ow_world.c.
static OwVillage BandSite(uint64_t seed, int band)
{
	static struct { uint64_t seed; int band, valid; OwVillage site; } cache[4];
	int i = band & 3;
	if (!cache[i].valid || cache[i].seed != seed || cache[i].band != band) {
		cache[i].site = OutpostSite(seed, band);
		cache[i].seed = seed;
		cache[i].band = band;
		cache[i].valid = 1;
	}
	return cache[i].site;
}

static int Band(int x)
{
	return x / kBand - (x % kBand < 0);
}

OwVillage OwOutpostAt(uint64_t seed, int x)
{
	OwVillage v = BandSite(seed, Band(x));
	return x >= v.left && x <= v.right ? v : (OwVillage){0};
}

OwVillage OwNearestOutpost(uint64_t seed, int x)
{
	OwVillage best = {0};
	int distance = 1000000;
	for (int i = 0; i * kBand < distance + kBand; i++) {
		for (int side = 0; side <= (i != 0); side++) {
			OwVillage v = BandSite(seed, Band(x) + (side ? i : -i));
			if (!v.count) continue;
			int d = x < v.left ? v.left - x : x > v.right ? x - v.right : 0;
			if (d < distance) best = v, distance = d;
		}
	}
	return best;
}

bool OwClaim(OwClaims *claims, int player, const OwVillage *v, int x)
{
	int best = -1, distance = 0;
	for (int i = 0; i < v->count; i++) {
		bool taken = false;
		for (int p = 0; p < 4; p++)
			if (claims->house[p] == i + 1 && claims->left[p] == v->left)
				taken = true;
		if (taken) continue;
		OwHouse h = v->houses[i];
		int d = x < h.left ? h.left - x : x > h.right ? x - h.right : 0;
		if (best < 0 || d < distance)
			best = i, distance = d;
	}
	if (best < 0) return false;
	claims->left[player] = v->left;
	claims->house[player] = best + 1;
	return true;
}

bool OwCanBuild(const OwClaims *claims, int player, const OwVillage *v, int x, int y)
{
	// Protect the settlement from the highest roof through the foundations.
	if (!v->count || x < v->left || x > v->right || y > v->floor + 2) return true;
	int top = v->floor;
	for (int i = 0; i < v->count; i++)
		if (v->houses[i].top < top) top = v->houses[i].top;
	if (y < top) return true;
	int i = claims->house[player] - 1;
	if (i < 0 || i >= v->count || claims->left[player] != v->left) return false;
	OwHouse h = v->houses[i];
	return x >= h.left && x <= h.right && y >= h.top && y <= v->floor;
}

int OwNearestVillageStart(uint64_t seed, int x)
{
	for (int d = 0; d < 1000000; d++) {
		OwVillage v = OwVillageAt(seed, x + d);
		if (!v.count) v = OwVillageAt(seed, x - d);
		if (v.count) return v.houses[0].left + 2;
	}
	return x;
}

// Ticket 138: village and outpost names, built from two original syllable tables
// (no Nintendo place names) and picked by a hash of (seed, left): deterministic,
// and at most 12 letters because every syllable is at most 6. Pure generation,
// like the rest of this file; the banner that shows the name is render-side
// (ow_hud.c), so nothing here enters the snapshot or the hash.
static const char *const kVillageSyllableA[] = {
	"MOSS", "FERN", "BRAM", "PIP", "ASH", "WILLOW", "OAK", "ELM",
	"REED", "SAGE", "HAZEL", "MAPLE", "BIRCH", "CEDAR", "POPPY", "IRIS",
	"BASIL", "THYME", "ROSE", "LILY", "VINE", "NETTLE", "SPRUCE", "ALDER",
	"ROWAN", "HOLLY", "IVY", "FEN",
};
static const char *const kVillageSyllableB[] = {
	"DALE", "HOLLOW", "FORD", "STEAD", "BROOK", "WICK", "VALE", "CROFT",
	"HOLT", "MEAD", "GLEN", "COPSE", "RIDGE", "DOWN",
};

void OwVillageName(uint64_t seed, int left, char out[kOwVillageNameSize])
{
	uint32_t h = OwHash3(seed + 138, left, 0);
	const char *a = kVillageSyllableA[h % (sizeof kVillageSyllableA / sizeof kVillageSyllableA[0])];
	const char *b = kVillageSyllableB[(h >> 8) % (sizeof kVillageSyllableB / sizeof kVillageSyllableB[0])];
	strcpy(out, a);
	strcat(out, b);
}

static int HouseTile(OwHouse h, int x, int y, int floor, bool chest)
{
	if (y == floor) return kMatPlank;
	if (y == h.top) return kMatRoof;
	if (x == h.left || x == h.right)
		return y >= floor - 2 ? kMatDoor : kMatPlank;
	if (y == floor - 1) {
		if (x == h.left + 1) return kMatBed;
		if (x == h.right - 1) return kMatVillageBench;
		if (chest && x == h.right - 3) return kMatChest;
	}
	return kMatBackWall;
}

void OwWorldChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	OwGenChunk(seed, cx, cy, out);
	if (cy >= 4) {
		for (int r = 0; r < kOwChunk; r++)
			for (int c = 0; c < kOwChunk; c++)
				if (out[r][c] == kMatAir && OwCaveCoinBlock(seed, cx * kOwChunk + c, cy * kOwChunk + r))
					out[r][c] = kMatCoinBlock;
		// Rare wild plants on the stepping stones of lava caves.
		for (int r = 0; r + 1 < kOwChunk; r++)
			for (int c = 0; c < kOwChunk; c++) {
				int x = cx * kOwChunk + c, y = cy * kOwChunk + r, depth;
				if (out[r][c] == kMatAir && out[r + 1][c] == kMatStone &&
				    !(OwHash3(seed + 162, x, y) & 15) && OwDeepBiomeAt(seed, x, y, &depth) == kBiomeIdLavaCave)
					out[r][c] = kMatPlant;
			}
		// Outposts below take precedence over cave blocks.
	}
	// Kingdom hills (120 +/- 4), trees and foundations fit in rows 96..127.
	int x0 = cx * kOwChunk, y0 = cy * kOwChunk;
	if (cy >= 6) {
		for (int c = 0; c < kOwChunk; c++) {
			int x = x0 + c;
			OwVillage v = OwOutpostAt(seed, x);
			if (!v.count) continue;
			for (int r = 0; r < kOwChunk; r++) {
				int y = y0 + r;
				if (y < v.floor - 7 || y > v.floor + 2) continue;
				int tile = y < v.floor ? kMatAir : kMatStone;
				if (x == v.left + 1 && y == v.floor - 4) tile = kMatGem;
				for (int i = 0; i < v.count; i++) {
					OwHouse h = v.houses[i];
					if (x >= h.left && x <= h.right && y >= h.top && y <= v.floor)
						tile = HouseTile(h, x, y, v.floor, i == 0);
				}
				out[r][c] = tile;
			}
		}
		return;
	}
	// Only chunks intersecting the surface band can have ground anchors.
	if (cy < 2 || cy > 4)
		return;
	uint8_t decor[kOwChunk][kOwChunk];
	OwDecorate(seed, cx, cy, out, decor);
	for (int c = 0; c < kOwChunk; c++) {
		int x = x0 + c;
		// Split plant anchors into two sizes without increasing density.
		// Structures below retain priority over the surface decorations.
		int row = OwSurface2(seed, x) - 1 - y0;
		if ((unsigned)row < kOwChunk && out[row][c] == kMatAir) {
			if (OwColumnVariant(seed, x) == kVariantSnow && !(OwHash3(seed + 162, x, row + y0) & 63))
				out[row][c] = kMatChest;
			else if (decor[row][c] == kDecorBush)
				out[row][c] = kMatBush;
			else if (decor[row][c] == kDecorPlant)
				out[row][c] = OwHash3(seed, x, 129) & 1 ? kMatPlant : kMatTuft;
		}
		if (OwSurfaceBiome(seed, x) == kSurfaceForest)
			for (int r = 0; r < kOwChunk; r++)
				if (decor[r][c] == (kDecorTrunk | kDecorBody) && out[r][c] == kMatAir)  // A cap until trees have crowns.
					out[r][c] = r && !decor[r - 1][c] ? kMatCap : kMatWood;
		if (cy != 3 || OwSurfaceBiome(seed, x) != kSurfaceKingdom) continue;
		OwVillage v = OwVillageAt(seed, x);
		if (!v.count) {
			for (int r = 0; r < kOwChunk; r++)
				if (decor[r][c] == (kDecorTrunk | kDecorBody))
					out[r][c] = (r == 0 || out[r - 1][c] == kMatAir) ? kMatCap : kMatStalk;
			continue;
		}
		int floor = v.floor - y0;
		for (int r = 0; r <= floor + 2; r++)
			out[r][c] = r < floor ? kMatAir : r == floor ? kMatGrass : kMatDirt;
		// Village grain between houses is covered by OwCanBuild, even after a house is claimed.
		if (x > v.houses[0].right && x < v.houses[1].left)
			out[floor - 1][c] = kMatTuft;
		// Choose distinct gaps cyclically, even when the village spans chunks.
		uint32_t roll = OwHash3(seed + 119, v.left, 0);
		int gaps = v.count - 1;
		int count = 1 + roll % (gaps < 3 ? gaps : 3);
		for (int j = 0; j < count; j++) {
			int gap = ((roll >> 8) + j) % gaps;
			if (x == (v.houses[gap].right + v.houses[gap + 1].left) / 2)
				out[floor - 4][c] = kMatCoinBlock;
		}
		for (int i = 0; i < v.count; i++) {
			OwHouse h = v.houses[i];
			if (x < h.left || x > h.right) continue;
			// A seeded offset guarantees at least one chest even in a three-house village.
			bool chest = i % 3 == OwHash3(seed + 131, v.left, 0) % 3;
			for (int y = h.top; y <= v.floor; y++)
				out[y - y0][c] = HouseTile(h, x, y, v.floor, chest);
		}
	}
}
