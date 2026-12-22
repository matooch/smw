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
	if (cy >= 4) {
		for (int r = 0; r < kOwChunk; r++)
			for (int c = 0; c < kOwChunk; c++)
				if (out[r][c] == kMatAir && OwCaveCoinBlock(seed, cx * kOwChunk + c, cy * kOwChunk + r))
					out[r][c] = kMatCoinBlock;
		return;
	}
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
			for (int y = h.top; y <= v.floor; y++)
				out[y - y0][c] = HouseTile(h, x, y, v.floor);
		}
	}
}
