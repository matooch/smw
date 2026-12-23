// Ticket 144: the underground biomes in the generated world. Seeds 1-3.
#include "test.h"
#include "ow_biome.h"
#include "ow_fort.h"
#include "ow_noise.h"
#include "ow_pocket.h"
#include "ow_pocket_draw.h"
#include "ow_village.h"
#include "ow_world.h"
#include <string.h>

enum { W = 8192, H = kOwWorldRows };
static uint8_t t[H][W], biome[H][W], twice[kOwChunk][kOwChunk];

static void Fill(uint64_t seed) {
	static uint8_t ch[kOwChunk][kOwChunk];
	for (int cx = 0; cx < W / kOwChunk; cx++)
		for (int cy = 0; cy < H / kOwChunk; cy++) {
			OwWorldChunk(seed, cx, cy, ch);
			for (int r = 0; r < kOwChunk; r++) memcpy(&t[cy * kOwChunk + r][cx * kOwChunk], ch[r], kOwChunk);
		}
	for (int y = 0; y < H; y++)
		for (int x = 0, d; x < W; x++) biome[y][x] = OwDeepBiomeAt(seed, x, y, &d);
}

// Generating chunks in the opposite order gives the same tiles.
static void CheckOrder(uint64_t seed) {
	for (int cx = 40; cx >= 0; cx--)
		for (int cy = H / kOwChunk - 1; cy >= 0; cy--) {
			OwWorldChunk(seed, cx, cy, twice);
			for (int r = 0; r < kOwChunk; r++)
				CHECK(!memcmp(twice[r], &t[cy * kOwChunk + r][cx * kOwChunk], kOwChunk));
		}
}

static void CheckTiles(uint64_t seed) {
	int leaks = 0, stray = 0, grass = 0, bells = 0, ore = 0, outpost = 0;
	int tiles[kBiomeIdCount + 1] = {0}, open[kBiomeIdCount + 1] = {0};
	int64_t liquid[kBiomeIdCount + 1][2] = {{0}};
	for (int y = 150; y < H - 1; y++)
		for (int x = 1; x < W - 1; x++) {
			int m = t[y][x], b = biome[y][x], below = t[y + 1][x], above = t[y - 1][x];
			tiles[b]++;
			open[b] += OwPassable(m);
			if (OwLiquid(m)) {
				// Liquids never flow, so nothing may hang: the sides and the bottom hold the pool.
				int side[3] = {t[y][x - 1], t[y][x + 1], below};
				for (int i = 0; i < 3; i++) leaks += side[i] != m && OwPassable(side[i]);
				leaks += OwLiquid(above) && above != m;
				if (!OwFortAt(seed, x, y, &(int){0}, &(int){0})) liquid[b][m == kMatLava]++;  // A stronghold brings its own water.
				bells += above == kMatAir && b == kBiomeIdFloodedMaze && y % kOwBiomePocketH > 14;
			}
			if ((OwLiquid(m) || m == kMatLedge) && b == kBiomeIdCount) stray++;
			if (b != kBiomeIdCount && m >= kMatCopper && m <= kMatGem) ore++;
			if (b != kBiomeIdCount && (m == kMatBed || m == kMatBackWall)) outpost++;
			// Bare dirt reads back from the level table as grass, covered dirt as dirt (ow_level.c).
			if (b == kBiomeIdRootHollow && (m == kMatDirt || m == kMatGrass)) grass += (m == kMatGrass) != OwPassable(above);
		}
	CHECK(leaks == 0);
	CHECK(stray == 0);
	CHECK(grass == 0);
	CHECK(bells > 0);
	CHECK(ore > 0);
	CHECK(outpost == 0);
	for (int b = kBiomeIdLavaLayer; b < kBiomeIdCount; b++) {
		printf("seed %d biome %d: %d tiles, %d%% open\n", (int)seed, b, tiles[b], tiles[b] ? 100 * open[b] / tiles[b] : 0);
		CHECK(tiles[b] > 0);
		CHECK(100 * open[b] > 25 * tiles[b]);
		CHECK((liquid[b][0] > 0) == (b == kBiomeIdFloodedMaze));
		CHECK((liquid[b][1] > 0) == (b == kBiomeIdLavaCave || b == kBiomeIdLavaLayer || b == kBiomeIdCastleRuins));
	}
}

// Every pocket holds the 60 x 30 tiles a stronghold needs, and lies wholly in its own cell.
static void CheckRoom(uint64_t seed) {
	for (int cy = 0; cy <= H / kOwBiomePocketH; cy++)
		for (int cx = 0; cx < W / kOwBiomePocketW; cx++) {
			int x0 = cx * kOwBiomePocketW, y0 = cy * kOwBiomePocketH, d;
			OwBiomeId b = OwDeepBiomeAt(seed, x0 + 40, y0 + 30, &d);
			if (b == kBiomeIdCount || b == kBiomeIdLavaLayer) continue;
			bool fort = false;  // A stronghold's rectangle need not follow the cells.
			for (int i = 0; i < 4; i++)
				fort |= OwFortRect(seed, x0 + (i & 1) * (kOwBiomePocketW - 1), y0 + (i >> 1) * (kOwBiomePocketH - 1)) != NULL;
			if (fort) continue;
			for (int v = 15; v < 45; v++)
				for (int u = 10; u < 70; u++)
					CHECK(OwDeepBiomeAt(seed, x0 + u, y0 + v, &d) == b);
		}
}

// Desert and snow are whole plains regions.
static void CheckVariants(void) {
	int seen[3] = {0};
	for (int x = -200000; x < 200000; x += 7) {
		OwGenVariant v = OwColumnVariant(1, x);
		seen[v] += OwSurfaceBiome(1, x) == kSurfacePlains;
		if (OwSurfaceBiome(1, x) != kSurfacePlains) CHECK(v == kVariantPlain);
		if (OwSurfaceRegion(1, x) == OwSurfaceRegion(1, x + 7)) CHECK(v == OwColumnVariant(1, x + 7));
	}
	int all = seen[0] + seen[1] + seen[2];
	printf("plains regions: meadow %d%%, desert %d%%, snow %d%%\n", 100 * seen[0] / all, 100 * seen[1] / all, 100 * seen[2] / all);
	for (int v = 0; v < 3; v++) CHECK(100 * seen[v] > 25 * all && 100 * seen[v] < 42 * all);
}

static int lake;
static int Lake(int x, int y) { (void)x; return y < 2 ? kMatAir : lake; }

static void CheckDraw(void) {
	uint16_t a[16], b[16];
	for (lake = kMatWater; lake <= kMatLava; lake++) {
		CHECK(OwPocketDrawRun(Lake, 0, 40, 16, 0, a) && a[0] && a[15]);
		CHECK(OwPocketDrawRun(Lake, 0, 32, 16, 0, a) && !a[0]);  // The wave's top row is clear.
		OwPocketDrawRun(Lake, 0, 34, 16, 0, a);
		OwPocketDrawRun(Lake, 0, 34, 16, 64, b);
		CHECK(memcmp(a, b, sizeof(a)));
	}
	CHECK(!OwPocketDrawRun(Lake, 0, 0, 16, 0, a));
	CHECK(OwPocketLook(kBiomeIdCount, kMatStone) == kMatStone);
	CHECK(OwPocketLook(kBiomeIdCastleRuins, kMatGold) == kMatGold);
	CHECK(OwPocketLook(kBiomeIdRootHollow, kMatGrass) == kLookRockEnd - 1);
}

int main(void) {
	for (uint64_t seed = 1; seed <= 3; seed++) {
		Fill(seed);
		CheckOrder(seed);
		CheckTiles(seed);
		CheckRoom(seed);
	}
	CheckVariants();
	CheckDraw();
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
