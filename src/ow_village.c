#include "ow_village.h"
#include "ow_landmark.h"
#include "ow_trove.h"
#include "ow_chasm.h"
#include "ow_decor.h"
#include "ow_plants.h"
#include "ow_well.h"
#include "ow_egg.h"
#include "ow_fort.h"
#include "ow_rng.h"
#include "ow_scene.h"
#include "ow_world.h"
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
		if (!OwInWorld((int)start) || !OwInWorld((int)start + width - 1)) continue;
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
static OW_THREAD_LOCAL struct { uint64_t seed; int band, valid; OwVillage site; } cache[4];
void OwOutpostForget(void) { memset(cache, 0, sizeof(cache)); }
static OwVillage BandSite(uint64_t seed, int band)
{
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
	int distance = OwWorldRules() >= kOwBounded ? OwWorldWidth(OwWorldRules()) : 1000000;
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

bool OwClaim(OwClaims *claims, int player, const OwVillage *v, int x, unsigned haunted)
{
	int best = -1, distance = 0;
	for (int i = 0; i < v->count; i++) {
		bool taken = haunted >> i & 1;
		for (int p = 0; p < kOwPlayers; p++)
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
	// Generated buildings and public space are editable. A player's claim
	// protects just their house, including its floor and roof.
	if (!v->count || y > v->floor) return true;
	for (int p = 0; p < kOwPlayers; p++) {
		int i = claims->house[p] - 1;
		if (p == player || i < 0 || i >= v->count || claims->left[p] != v->left) continue;
		OwHouse h = v->houses[i];
		if (x >= h.left && x <= h.right && y >= h.top) return false;
	}
	return true;
}

int OwNearestVillageStart(uint64_t seed, int x)
{
	int limit = 1000000;
	if (OwWorldRules() >= kOwBounded) {
		if (x < OwWorldLeft()) x = OwWorldLeft();
		if (x > OwWorldRight()) x = OwWorldRight();
		limit = OwWorldWidth(OwWorldRules());
	}
	for (int d = 0; d < limit; d++) {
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

// Rows from..to of column c hold nothing but air, plants and the hills behind.
static bool Open(const uint8_t out[kOwChunk][kOwChunk], int c, int from, int to)
{
	if (from < 0 || to >= kOwChunk) return false;
	for (int r = from; r <= to; r++)
		if (out[r][c] != kMatAir && !OwFoliage(out[r][c]) && !OwHillBody(out[r][c])) return false;
	return true;
}

// The solid and floating part of the decoration pass, where the scenes left room: pipes of 2-3 rows, single blocks
// or rows of 3, and coins.
static void PlaceDecor(uint64_t seed, int x0, int y0, const uint8_t decor[kOwChunk][kOwChunk], uint8_t out[kOwChunk][kOwChunk])
{
	for (int r = 0; r < kOwChunk; r++) {
		bool line = false;  // The coin line being copied: half of them, whole or not at all.
		for (int c = 0; c < kOwChunk; c++) {
			int x = x0 + c, d = decor[r][c], ground = OwSurface2(seed, x) - y0;
			if (d == kDecorNone || d & kDecorBody || r >= ground || (x > 10 && x < 22) || OwShaftNear(seed, x, 3)) continue;  // Column 16: the start.
			uint32_t h = OwHash3(seed + 0x164B10u, x, r + y0);
			if (d == kDecorPipe && h % 3 && c + 1 < kOwChunk && ground < kOwChunk) {
				int top = ground - 2 - (int)(h >> 8) % 2;
				if (!Open(out, c, top - 3, ground - 1) || !Open(out, c + 1, top - 3, ground - 1)) continue;
				for (int y = top; y < ground; y++) out[y][c] = out[y][c + 1] = kMatPipe;
				for (int i = 0; i < 2; i++)  // Covered grass reads back as dirt (ow_level.c).
					if (out[ground][c + i] == kMatGrass) out[ground][c + i] = kMatDirt;
			} else if (d == kDecorQBlock || d == kDecorTurnBlock) {
				int w = d == kDecorTurnBlock && c + 2 < kOwChunk ? 3 : 1;
				for (int i = 0; i < w; i++)
					if (OwSurface2(seed, x + i) != ground + y0 || !Open(out, c + i, r - 3, r) || !Open(out, c + i, r, ground - 1)) w = 0;
				for (int i = 0; i < w; i++) out[r][c + i] = i == w / 2 ? kMatCoinBlock : kMatBrick;
			} else if (d == kDecorCoin) {
				if (!c || decor[r][c - 1] != kDecorCoin) {
					line = h & 1;
					for (int i = c; i < kOwChunk && decor[r][i] == kDecorCoin; i++) line &= out[r][i] == kMatAir && (!r || out[r - 1][i] == kMatAir);
				}
				if (line) out[r][c] = kMatCoin;
			}
		}
	}
}

static void Settle(bool plants, uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	OwGenChunk(seed, cx, cy, out);
	if (cy >= 4) {
		for (int r = 0; r < kOwChunk; r++)
			for (int c = 0; c < kOwChunk; c++)
				if (out[r][c] == kMatAir && OwCaveCoinBlock(seed, cx * kOwChunk + c, cy * kOwChunk + r))
					out[r][c] = kMatCoinBlock;
		// Outposts below take precedence over cave blocks.
	}
	// Kingdom hills (120 +/- 4), trees and foundations fit in rows 96..127.
	int x0 = cx * kOwChunk, y0 = cy * kOwChunk;
	if (plants && cy >= 4) OwCavePlants(seed, x0, y0, out);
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
	OwScenePaint(seed, cx, cy, out);
	PlaceDecor(seed, x0, y0, decor, out);
	for (int c = 0; c < kOwChunk; c++) {
		int x = x0 + c;
		// Split plant anchors into two sizes without increasing density.
		// Structures below retain priority over the surface decorations.
		int row = OwSurface2(seed, x) - 1 - y0;
		if ((unsigned)row < kOwChunk && (out[row][c] == kMatAir || OwHillBody(out[row][c]))) {
			if (OwColumnVariant(seed, x) == kVariantSnow && !(OwHash3(seed + 162, x, row + y0) & 63))
				out[row][c] = kMatChest;
			else if (decor[row][c] == kDecorBush)
				out[row][c] = kMatBush;
			else if (decor[row][c] == kDecorPlant)
				out[row][c] = OwHash3(seed, x, 129) & 1 ? kMatPlant : kMatTuft;
		}
		if (plants && !OwShaftNear(seed, x, 3)) {
			if ((unsigned)row < kOwChunk && (!out[row][c] || OwFoliage(out[row][c]) || OwHillBody(out[row][c]))) {
				int t = OwFieldPlant(seed, x, out[row][c]);
				if (t != out[row][c] && x != OwWellInRegion(seed, OwSurfaceRegion(seed, x)))
					out[row][c] = t;
			}
			OwSurfaceFamily family = OwSurfaceBiome(seed, x);
			if (family == kSurfaceForest || family == kSurfaceSky) {
				for (int r = 0; r < kOwChunk && r < row; r++) {
					// Reserve the high plant anchor for a vine, never a flower standing on a hill.
					if (out[r][c] == kMatPlant) out[r][c] = kMatTuft;
					int above = r ? out[r - 1][c] : kMatAir;
					if (r < row - 1 && !out[r][c] && (above == kMatCap || above == kMatLeaf || above == kMatLedge) &&
					    OwHash3(seed + 150, x, y0 + r) % 3 == 0) out[r][c] = kMatPlant;
				}
			}
		}
		if (cy != 3 || OwSurfaceBiome(seed, x) != kSurfaceKingdom) continue;
		OwVillage v = OwVillageAt(seed, x);
		if (!v.count) {
			// A mushroom to jump on, three wide, where nothing else stands.
			int top = 0, base = OwSurface2(seed, x) - 1 - y0;
			while (top < kOwChunk && decor[top][c] != (kDecorTrunk | kDecorBody)) top++;
			int room = top < 4 ? 0 : top - 4;  // To jump on it, below any blocks.
			if (!c || c == kOwChunk - 1 || base >= kOwChunk || top > base || !Open(out, c, top, base) ||
			    !Open(out, c - 1, room, top + 1) || !Open(out, c, room, top) || !Open(out, c + 1, room, top + 1) ||
			    OwShaftNear(seed, x, 2)) continue;
			for (int r = top; r <= base; r++) out[r][c] = r == top ? kMatCap : kMatStalk;
			out[top][c - 1] = out[top][c + 1] = kMatCap;
			continue;
		}
		int floor = v.floor - y0;
		for (int r = 0; r <= floor + 2; r++)
			out[r][c] = r < floor ? kMatAir : r == floor ? kMatGrass : kMatDirt;
		if (plants && x == v.houses[0].left - 1) out[floor - 1][c] = kMatPlant;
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

static bool Holds(int t) { return !OwPassable(t) || OwOneWay(t); }

// The chunk without its scattered chests. False outside the world.
static bool Plain(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	int first = cx * kOwChunk;
	if (!OwInWorld(first) && !OwInWorld(first + kOwChunk - 1)) {
		memset(out, kMatBedrock, kOwChunk * kOwChunk);
		return false;
	}
	Settle(true, seed, cx, cy, out);
	int x, y;
	if ((cy == 4 || cy == 5) && OwEggChest(seed, &x, &y) && x - cx * kOwChunk >= 0 && x - cx * kOwChunk < kOwChunk && y / kOwChunk == cy)
		out[y % kOwChunk][x - cx * kOwChunk] = kMatChest;
	if (OwWorldRules() >= 1 && cy <= 6)  // Ticket 241: the chasms, over hills, trees and caves; the strongholds keep off them.
		for (int c = 0; c < kOwChunk; c++) {
			OwChasm hole;
			if (!OwChasmAt(seed, cx * kOwChunk + c, &hole)) continue;
			for (int r = 0; r < kOwChunk; r++) {
				int t = OwChasmTile(&hole, seed, cx * kOwChunk + c, cy * kOwChunk + r);
				if (t >= 0) out[r][c] = (uint8_t)t;
			}
		}
	if (OwWorldRules() >= 1 && cy >= 5 && cy <= 12)  // Ticket 243: the chambers, rows 190 to 400.
		for (int c = 0; c < kOwChunk; c++) {
			int x0 = cx * kOwChunk + c;
			// A column can hold the tunnel or the wall of the room in the region beside it.
			for (int k = -1; k <= 1; k++) {
				OwChamber room;
				int region = x0 / kOwChamberRegion - (x0 % kOwChamberRegion < 0) + k;
				if (!OwChamberIn(seed, region, &room) || x0 < room.left - 25 || x0 >= room.left + room.width + 25) continue;
				for (int r = 0; r < kOwChunk; r++) {
					int t = OwChamberTile(&room, seed, x0, cy * kOwChunk + r);
					if (t >= 0) out[r][c] = (uint8_t)t;
				}
				// Ticket 280: a plant whose ground or roof the chamber dug away goes with it. Past the chunk's floor, what
				// was not dug is taken to be there. Past its ceiling, nothing is: a hung plant there is rare.
				for (int r = 0; r < kOwChunk && OwWorldRules() & kOwTroves; r++) {
					if (!OwFoliage(out[r][c])) continue;
					int y = cy * kOwChunk + r;
					bool below = OwChamberTile(&room, seed, x0, y + 1) == kMatAir, above = OwChamberTile(&room, seed, x0, y - 1) == kMatAir;
					bool held = (r < kOwChunk - 1 ? Holds(out[r + 1][c]) : !below) || (r && Holds(out[r - 1][c]));
					if ((below || above) && !held) out[r][c] = kMatAir;
				}
			}
		}
	if (OwWorldRules() & kOwLandmarks) OwLandmarkChunk(seed, cx, cy, out);
	OwFortChunk(seed, cx, cy, true, out);  // Over caves, outposts and trees (ticket 082).
	// Clip after all structures, including in the partial edge chunk.
	if (!OwInWorld(first) || !OwInWorld(first + kOwChunk - 1))
		for (int c = 0; c < kOwChunk; c++)
			if (!OwInWorld(first + c))
				for (int r = 0; r < kOwChunk; r++) out[r][c] = kMatBedrock;
	return true;
}

void OwWorldChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	if (Plain(seed, cx, cy, out) && OwWorldRules() & kOwTroves) OwTroveChunk(seed, cx, cy, out);
}

bool OwTroveAt(uint64_t seed, int x, int y)
{
	uint8_t tiles[kOwChunk][kOwChunk];
	return OwWorldRules() & kOwTroves && OwGenTile(seed, x, y) == kMatChest &&
	       Plain(seed, x >> 5, y >> 5, tiles) && tiles[y & 31][x & 31] != kMatChest;
}

// Wells must keep their pre-150 sites, even in an older save. Query the original
// surface directly so a well search never re-enters the world chunk cache.
bool OwWellBaseClear(uint64_t seed, int x, int y)
{
	uint8_t tiles[kOwChunk][kOwChunk];
	for (int j = 0; j <= 2; j++) {
		int row = y - j;
		if (!j || (row & 31) == 31) {
			Settle(false, seed, x >> 5, row >> 5, tiles);
			OwFortChunk(seed, x >> 5, row >> 5, false, tiles);  // The ghost houses came later, and keep off the wells.
		}
		int t = tiles[row & 31][x & 31];
		if (j ? t != kMatAir : t < kMatGrass || t > kMatIce) return false;
	}
	return true;
}
