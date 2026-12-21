#include "ow_village.h"
#include "ow_decor.h"
#include "ow_rng.h"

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

static int HouseTile(OwHouse h, int x, int y, int floor)
{
	if (y == floor) return kMatPlank;
	if (y == h.top) return kMatRoof;
	if (x == h.left || x == h.right)
		return y >= floor - 2 ? kMatDoor : kMatPlank;
	if (y == floor - 1) {
		if (x == h.left + 1) return kMatBed;
		if (x == h.right - 1) return kMatVillageBench;
		if (x == h.right - 3) return kMatChest;
	}
	return kMatBackWall;
}

void OwWorldChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	OwGenChunk(seed, cx, cy, out);
	// Kingdom hills (120 +/- 4), trees and foundations fit in rows 96..127.
	int x0 = cx * kOwChunk, y0 = cy * kOwChunk;
	if (cy != 3 || (OwSurfaceBiome(seed, x0) != kSurfaceKingdom &&
	    OwSurfaceBiome(seed, x0 + kOwChunk - 1) != kSurfaceKingdom))
		return;
	uint8_t decor[kOwChunk][kOwChunk];
	OwDecorate(seed, cx, cy, out, decor);
	for (int c = 0; c < kOwChunk; c++) {
		int x = x0 + c;
		if (OwSurfaceBiome(seed, x) != kSurfaceKingdom) continue;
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
		for (int i = 0; i < v.count; i++) {
			OwHouse h = v.houses[i];
			if (x < h.left || x > h.right) continue;
			for (int y = h.top; y <= v.floor; y++)
				out[y - y0][c] = HouseTile(h, x, y, v.floor);
		}
	}
}
