// Surface scenery (ticket 164): chunk order, every top within a jump, a clear way along the ground, clear villages,
// shafts and spawn, and something to climb every two screens.
#include "test.h"
#include "ow_fort.h"
#include "ow_scene.h"
#include "ow_village.h"
#include "ow_world.h"
#include <stdlib.h>
#include <string.h>

enum { kW = 6000, kH = 48, kX0 = -3000 };
static uint8_t t[kH][kW];      // The world from row top[] on: t[r][c] is column kX0 + c, row surface - 40 + r.
static uint8_t reached[kH][kW];
static int surf[kW];

static int Scenery(int id) { return (id >= kMatHillTop && id <= kMatCoin) || id == kMatCap || id == kMatLedge; }
static int Stand(int r, int c)
{
	return r >= 2 && (!OwPassable(t[r][c]) || OwOneWay(t[r][c])) && OwPassable(t[r - 1][c]) && OwPassable(t[r - 2][c]);
}

static void Order(uint64_t seed)
{
	static uint8_t a[24][3][kOwChunk][kOwChunk], b[kOwChunk][kOwChunk];
	for (int i = 0; i < 24; i++)
		for (int cy = 2; cy < 5; cy++) OwWorldChunk(seed, i - 12, cy, a[i][cy - 2]);
	for (int i = 23; i >= 0; i--)
		for (int cy = 4; cy >= 2; cy--) {
			if (i % 3 == 0) OwWorldChunk(seed + 1, i * 7, cy, b);  // Another world in between.
			OwWorldChunk(seed, i - 12, cy, b);
			CHECK(!memcmp(a[i][cy - 2], b, sizeof b));
		}
}

static void Load(uint64_t seed)
{
	for (int c = 0; c < kW; c++) {
		surf[c] = OwSurface2(seed, kX0 + c);
		for (int r = 0; r < kH; r++) t[r][c] = OwGenTile(seed, kX0 + c, surf[c] - 40 + r);
	}
}

// Spread from the ground: a jump goes up at most kOwSceneRise rows and across at most 3 columns; a fall any number.
static void Reach(uint64_t seed)
{
	memset(reached, 0, sizeof reached);
	for (int c = 0; c < kW; c++) reached[40][c] = !OwPassable(t[40][c]);
	for (int changed = 1; changed;) {
		changed = 0;
		for (int c = 3; c < kW - 3; c++)
			for (int r = 2; r <= 40; r++) {
				if (reached[r][c] || !Stand(r, c)) continue;
				for (int d = -3; d <= 3 && !reached[r][c]; d++) {
					int low = r - (surf[c + d] - surf[c]) + kOwSceneRise;  // Rows count from each column's own ground.
					for (int from = low; from >= 2 && !reached[r][c]; from--)
						if (from < kH && reached[from][c + d]) reached[r][c] = 1, changed = 1;
				}
			}
	}
	int tops = 0, missed = 0;
	for (int c = 60; c < kW - 60; c++)
		for (int r = 2; r < 40; r++)
			if (OwOneWay(t[r][c]) && !OwFortHouseNear(seed, kX0 + c, kLotRamp) && Stand(r, c)) tops++, missed += !reached[r][c];
	CHECK(tops > 1500);
	CHECK(!missed);
}

static int Walk(int c)  // The row to walk on: the ground, or a pipe on it.
{
	int r = 40;
	while (r > 0 && !OwPassable(t[r - 1][c])) r--;
	return surf[c] - 40 + r;
}

static void Paths(void)
{
	for (int c = 1; c < kW; c++) {
		if (OwPassable(t[40][c]) || OwPassable(t[40][c - 1])) continue;  // A shaft.
		CHECK(abs(Walk(c) - Walk(c - 1)) <= kOwSceneRise);
		for (int r = 3; r < 38; r++)  // Two free rows under every floating block.
			if ((t[r][c] == kMatCoinBlock || t[r][c] == kMatBrick) && OwPassable(t[r + 1][c]))
				CHECK(OwPassable(t[r + 2][c]) && !OwOneWay(t[r + 1][c]) && !OwOneWay(t[r + 2][c]));
		// Covered grass would read back as dirt and be stored as an edit.
		if (t[40][c] == kMatGrass) CHECK(OwPassable(t[39][c]));
	}
}

// Every tree gives wood, and most screens have one.
static void Wood(uint64_t seed)
{
	int far = 0, bare = 0, trees = 0;
	for (int c = 0; c < kW; c++) {
		int left, wood = 0, foot = 0;
		for (int r = 2; r < 40; r++) if (t[r][c] == kMatWood) wood = 1, foot = r;
		trees += wood;
		bare = wood || OwVillageSite(seed, kX0 + c, &left) ? 0 : bare + 1;
		if (bare > far) far = bare;
		OwGrove g;
		if (wood && OwGroveNear(seed, kX0 + c, surf[c] - 40 + foot, &g)) CHECK(g.ground - g.top >= 4);
	}
	printf("seed %d: %d trees in %d columns, at most %d without\n", (int)seed, trees, kW, far);
	CHECK(trees > kW / 60);
}

static int Clearings(uint64_t seed, int seen[kStyleCount])
{
	int bare = 0, most = 0;
	for (int c = 0; c < kW; c++) {
		int x = kX0 + c, climb = 0, left;
		bool village = OwVillageSite(seed, x, &left), shaft = OwShaftNear(seed, x, 1);
		for (int r = 0; r < 40; r++) {
			int id = t[r][c];
			if (village || shaft) CHECK(!Scenery(id));
			climb |= OwOneWay(id) || id == kMatPipe || id == kMatBrick || id == kMatCoinBlock;
		}
		seen[OwStyleOf(seed, x)] += climb;
		bare = climb || village || OwFortHouseNear(seed, x, kLotRamp) ? 0 : bare + 1;
		if (bare > most) most = bare;
	}
	return most;
}

// Simulate earlier cuts and a stone placed in the middle of the crown.
static int column, cut, replaced, drops;
static uint8_t Live(int x, int y)
{
	if (x == column && y == replaced) return kMatStone;
	if (x == column && y >= cut && y > replaced) return kMatAir;
	return OwGenTile(1, x, y);
}

static void Collect(int player, int x, int y, int tile)
{
	CHECK(player == 2 && tile == Live(x, y));
	CHECK(tile == kMatLeaf || tile == kMatLeafTop || tile == kMatCap || tile == kMatLedge);
	CHECK(x != column || y != replaced);
	drops++;
}

static void Cut(int x, int top, int base, int trunk, int expected)
{
	column = x;
	replaced = top;
	drops = 0;
	cut = base;
	OwFellCrown(1, x, cut, trunk, Live, Collect, 2);
	CHECK(!drops);  // A higher segment survives.
	cut = top + 1;
	OwFellCrown(1, x, cut, trunk, Live, Collect, 2);
	CHECK(drops == expected);
}

static void Run(void)
{
	Cut(529, 119, 121, kMatWood, 7);
	Cut(-4078, 116, 118, kMatStalk, 2);
	Cut(-307, 319, 347, kMatStalk, 6);  // Underground, across a chunk boundary.
	// A second cellar post at -60 still holds the walkway.
	column = -73;
	replaced = 249;
	cut = 250;
	drops = 0;
	CHECK(OwGenTile(1, -60, 250) == kMatStalk);
	OwFellCrown(1, column, cut, kMatStalk, Live, Collect, 2);
	CHECK(!drops);
	int seen[kStyleCount] = {0};
	for (uint64_t seed = 1; seed <= 8; seed++) {
		Order(seed);
		Load(seed);
		Reach(seed);
		Paths();
		Wood(seed);
		int most = Clearings(seed, seen);
		printf("seed %d: %d columns at most with nothing to climb\n", (int)seed, most);
		CHECK(most <= 32);
		for (int c = 12; c < 21; c++) CHECK(OwPassable(t[39][c - kX0]) && OwPassable(t[38][c - kX0]));
	}
	for (int i = 0; i < kStyleCount; i++) CHECK(seen[i] > 100);
}

TEST_MAIN(Run())
