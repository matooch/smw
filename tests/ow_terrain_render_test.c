#include "test.h"
#include "ow_terrain_render.h"
#include "ow_blob.h"
#include "ow_slope.h"
#include "ow_world.h"
#include "ow_items.h"
#include "assets/art/blocks.inc"
#include "ow_matdraw.h"
#include "ow_terrain_pack.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Spike 066: the extended terrain layer is a pure function of the cells. Runs from the repo root (assets/ow_terrain.dat).
static int g_mode;  // 0 flat dirt slab, 1 dirt over stone, 2 random dirt/stone
static int Cell(int tx, int ty) {
	if (ty < 0) return 0;
	if (ty >= 40 || tx < 0 || tx >= 64) return kOwTerrainOutOfRange;
	if (g_mode == 2) { unsigned h = (unsigned)tx * 2654435761u ^ (unsigned)ty * 40503u; h ^= h >> 13; return 2 + (int)(h & 1); }
	if (ty < 10) return 0;
	if (ty == 10) return 1;
	return g_mode == 1 && ty >= 14 ? 3 : 2;
}

static void Frame(uint16_t *out /* 256 * 224 */) {
	int x, y;
	for (y = 0; y < 224; ++y)
		for (x = 0; x < 256; x += 8) OwTerrainRenderRun(Cell, 160 + x, 160 + y, 8, 0, out + y * 256 + x);
}

// A mixed neighbourhood at a world coordinate outside the first window. Compare against
// the packed bitplanes directly, including flips, transparency and world-space variant.
static int material;
static int Sample(int x, int y) {
	if (x == 700 && y == 344) return material;
	return x >= 700 && y >= 344 ? kMatWood : kMatAir;  // Wood never blends.
}

static void CheckMaterials(void) {
	int frame = OwBlobFrame(OwBlobMask(0, 1, 1, 0, 0, 1, 0, 0), 700, 344);
	for (material = kMatGrass; material <= kMatNova; material++) {
		if (!OwNaturalMaterial(material)) continue;
		const OwTerrainPackData *pack = OwTerrainPack(OwMatPackName(OwMatDrawOf(material)->pack));
		CHECK(pack && pack->registry_id == material);
		if (!pack) continue;
		int visible = 0;
		for (int y = 0; y < 16; y++) {
			uint16_t row[16] = {0};
			CHECK(OwTerrainRenderRun(Sample, 700 * 16, 344 * 16 + y, 16, 0, row));
			for (int x = 0; x < 16; x++) {
				uint16_t word = pack->frames[4 * frame + 2 * (x / 8) + y / 8];
				const uint8_t *tile = pack->tiles + 24 * (word & 0x3fff);
				int r = (y & 7) ^ (word & 0x8000 ? 7 : 0);
				int bit = 1 << ((x & 7) ^ (word & 0x4000 ? 0 : 7));
				int c = !!(tile[2*r] & bit) + 2 * !!(tile[2*r+1] & bit) + 4 * !!(tile[16+r] & bit);
				uint16_t color = c ? pack->palette[c - 1] : 0;
				CHECK(row[x] == (c ? 0x8000 | color : 0));
				visible += row[x] != 0;
			}
		}
		CHECK(visible > 0);
	}
}

static void CheckBlockArt(void) {
	uint16_t row[16], later[16];
	int count = 0;
	for (material = kMatCoal + 1; material <= kOwItemIdMax; ++material) {
		if (material == kOwItemPipe) continue;  // Its cells are kMatPipe, which the scenery draws.
		if (OwItem(material)->kind != kKindBlock &&
		    material != kMatCastleStone && material != kMatVillageBench) continue;
		int visible = 0, changed = 0;
		for (int y = 0; y < 16; ++y) {
			CHECK(OwTerrainRenderRun(Sample, 700 * 16, 344 * 16 + y, 16, 0, row));
			CHECK(OwTerrainRenderRun(Sample, 700 * 16, 344 * 16 + y, 16, 49, later));
			changed |= memcmp(row, later, sizeof(row)) != 0;
			for (int x = 0; x < 16; ++x) visible += row[x] != 0;
		}
		CHECK(visible > 0);
		if (material == kMatGlass || material == kMatBed || material == kMatBench) CHECK(visible < 256);
		CHECK(changed == (material == kOwTorch || material == kMatFurnace || material == kMatPot));
		++count;
	}
	CHECK(count == 24);
	// Drawings without world ids yet must also survive the map build.
	const int extra[] = {kBlockLadder, kBlockTable, kBlockChair, kBlockBanner};
	for (int i = 0; i < 4; ++i) {
		int visible = 0;
		for (int y = 0; y < 16; ++y)
			for (int x = 0; x < 16; ++x)
				visible += kBlockColors[kBlockPixels[extra[i]][y][x]] != 0;
		CHECK(visible > 0 && visible < 256);
	}
}

static int Interior(int x, int y) {
	return x == 0 && y == 0 ? material : kMatBackWall;
}

static void CheckFurniture(void) {
	for (material = kMatBed; material <= kMatVillageBench; material++) {
		for (int y = 0; y < 16; y++) {
			uint16_t row[16] = {0};
			CHECK(OwTerrainRenderRun(Interior, 0, y, 16, 0, row));
			for (int x = 0; x < 16; x++) CHECK(row[x] != 0);
		}
	}
}

// A solid-to-solid edit leaves the blob mask unchanged but moves the seam.
// Reverting the edit must also restore every pixel, including partial runs.
static int reads;
static int Neighbour(int x, int y) {
	++reads;
	return x == 1 && y == 0 ? material : kMatStone;
}

static void CheckSeamEdit(void) {
	uint16_t original[256], edited[256], restored[256];
	material = kMatDirt;
	OwTerrainBeginDraw(Neighbour);
	for (int y = 0; y < 16; ++y)
		CHECK(OwTerrainRenderRun(Neighbour, 0, y, 16, 0, original + 16 * y));
	if (OwTerrainBeginDraw(Neighbour)) {
		reads = 0;
		for (int y = 0; y < 16; ++y)
			CHECK(OwTerrainRenderRun(Neighbour, 0, y, 16, 0, restored + 16 * y));
		CHECK(reads == 9);  // One neighbourhood validation, no blend field sampling.
		CHECK(memcmp(original, restored, sizeof(original)) == 0);
	}
	material = kMatStone;
	OwTerrainBeginDraw(Neighbour);
	for (int y = 0; y < 16; ++y)
		CHECK(OwTerrainRenderRun(Neighbour, 0, y, 16, 0, edited + 16 * y));
	CHECK(memcmp(original, edited, sizeof(original)) != 0);
	material = kMatDirt;
	OwTerrainBeginDraw(Neighbour);
	for (int y = 0; y < 16; ++y) {
		CHECK(OwTerrainRenderRun(Neighbour, 5, y, 11, 0, restored + 16 * y + 5));
		CHECK(OwTerrainRenderRun(Neighbour, 0, y, 5, 0, restored + 16 * y));
	}
	CHECK(memcmp(original, restored, sizeof(original)) == 0);
}

// Ticket 253: any two grounds change each other's pixels where they meet, and nothing else does.
static int left, right;
static int Pair(int x, int y) { (void)y; return x < 0 ? left : right; }

static void CheckPairs(void) {
	static const int ground[] = {kMatGrass, kMatDirt, kMatStone, kMatSand, kMatGravel, kMatClay, kMatMud, kMatSnow, kMatIce,
		kMatCopper, kMatCoal, kMatNova, kMatBedrock, kMatEnd, kMatEnd + 6, kMatWood};
	enum { COUNTG = sizeof(ground) / sizeof(*ground) };
	for (int a = 0; a < COUNTG; a++)
		for (int b = 0; b < COUNTG; b++) {
			uint16_t own[16], seam[16];
			int changed = 0;
			for (int y = 0; y < 16; y++) {
				for (int side = 0; side < 2; side++) {  // The heavier ground may take all of the seam.
					left = right = side ? ground[b] : ground[a];
					OwTerrainRenderRun(Pair, side * 16 - 16, y, 16, 0, own);
					left = ground[a], right = ground[b];
					OwTerrainRenderRun(Pair, side * 16 - 16, y, 16, 0, seam);
					changed += memcmp(own, seam, sizeof(own)) != 0;
				}
			}
			int body[2] = {ground[a], ground[b]};
			for (int i = 0; i < 2; i++) body[i] = body[i] >= kMatEnd ? body[i] : OwMatDrawOf(body[i])->body;
			CHECK((changed > 8) == (body[0] != body[1] && body[0] != kMatWood && body[1] != kMatWood));
		}
}

static int surface;
static int Flat(int x, int y) { return y < 0 ? kMatAir : surface; }

static void CheckSlopes(int t, int base) {
	surface = t;
	CHECK(OwSlopeShape(t, 0, base, 0, t, t, base) == -1);
	CHECK(OwSlopeShape(t, 0, base, t, 0, base, t) == 1);
	CHECK(!OwSlopeShape(t, kMatPlant, base, t, 0, base, t));
	CHECK(!OwSlopeShape(t, kMatChest, base, t, 0, base, t));
	CHECK(!OwSlopeShape(t, 0, 0, t, 0, base, t));
	CHECK(!OwSlopeShape(t, 0, base, t, 0, base, 0));
	uint16_t flat[16][16], row[16];
	OwTerrainBeginDraw(Flat);
	for (int y = 0; y < 16; y++)
		CHECK(OwTerrainRenderRun(Flat, -16, y, 16, 0, flat[y]));
	for (int d = -1; d <= 1; d += 2)
		for (int y = 0; y < 16; y++) {
			for (int x = 0; x < 16; x += 8)
				OwTerrainSlopeRun(t, d, x - 16, y, 8, row + x);
			for (int x = 0; x < 16; x++) {
				int r = y - (d > 0 ? x : 15 - x);
				CHECK(row[x] == (r < 0 ? 0 : flat[r][x]));
			}
		}
}

int main(void) {
	static uint16_t a[256 * 224], b[256 * 224];
	uint16_t air[16];
	int i, solid = 0, mixed = 0;

	CHECK(OwTerrainRenderReady());
	CheckSlopes(kMatGrass, kMatDirt);
	CheckSlopes(kMatSand, kMatSand);
	CheckMaterials();
	CheckBlockArt();
	CheckFurniture();
	CheckSeamEdit();
	CheckPairs();
	CHECK(OwTerrainRenderRun(Cell, 0, 0, 8, 0, air) == 0);  // Sky.
	g_mode = 1;
	Frame(a); Frame(b);
	for (i = 0; i < 256 * 224; ++i) { CHECK(a[i] == b[i]); solid += (a[i] >> 15) & 1; }
	CHECK(solid > 256 * 224 / 2);
	/* Stone starts at world row 14*16 = 224 (frame row 64). Above the blend band the picture is the all-dirt one. */
	{
		int diff_above = 0, diff_below = 0;
		g_mode = 0; Frame(b);
		g_mode = 1; Frame(a);
		for (i = 0; i < 256 * 224; ++i) {
			int y = i / 256;
			if (a[i] != b[i]) { if (y < 64 - 8) ++diff_above; else ++diff_below; }
		}
		CHECK(diff_above == 0);
		CHECK(diff_below > 1000);
	}
	g_mode = 0;
	Frame(a);
	for (i = 0; i < 256 * 224; ++i) mixed += (a[i] >> 15) & 1;
	CHECK(mixed > 0);
	if (getenv("OW_BENCH")) {
		struct timespec t0, t1; int n = 200, k; double ms;
		g_mode = 2;  /* Worst case: every cell borders the other material. */
		clock_gettime(CLOCK_MONOTONIC, &t0);
		for (k = 0; k < n; ++k) Frame(a);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / n;
		printf("bench: full 256x224 screen, random dirt/stone cells: %.3f ms per frame\n", ms);
		g_mode = 0;
		clock_gettime(CLOCK_MONOTONIC, &t0);
		for (k = 0; k < n; ++k) Frame(a);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = ((t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6) / n;
		printf("bench: full screen, uniform dirt (autotile only): %.3f ms per frame\n", ms);
	}
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
