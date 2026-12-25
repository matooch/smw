// Ticket 226: water that flows, on small maps. '#' stone, '~' water, ' ' air, 'o' the block that is broken.
// Ticket 228: 'L' lava, 'S' the stone it becomes, '!' torch, '"' plant, '$' coin, 'D' an open door.
#include <string.h>
#include "test.h"
#include "ow_flow.h"
#include "ow_gen2.h"

enum { kW = 64, kH = 64 };
static char map[kH][kW + 1];
static int ox, oy, filled;

static int Tile(int x, int y)
{
	if ((unsigned)x >= kW || (unsigned)y >= kH)
		return kMatStone;
	char c = map[y][x];
	return c == '~' ? kMatWater : c == ' ' ? kMatAir : c == 'L' ? kMatLava : c == '!' ? kOwTorch : c == '"' ? kMatPlant :
	       c == '$' ? kMatCoin : c == 'D' ? kMatDoor : kMatStone;
}

static bool Fill(int x, int y)
{
	if (!OwFlowEmpty(Tile(x, y)))
		return false;
	map[y][x] = '~', filled++;
	return true;
}

static void Harden(int x, int y) { map[y][x] = 'S'; }

static const OwFlowWorld kWorld = {Tile, Fill, Harden};
static OwFlow flow;

static void Load(const char *const *rows, int n)
{
	memset(map, '#', sizeof(map));
	memset(&flow, 0, sizeof(flow));
	filled = 0;
	for (int y = 0; y < n; y++)
		for (int x = 0; rows[y][x]; x++) {
			map[y][x] = rows[y][x];
			if (rows[y][x] == 'o')
				map[y][x] = ' ', ox = x, oy = y;
		}
}

static void Run(void)
{
	for (int i = 0; i < 20000 && flow.count; i++)
		OwFlowStep(&flow, &kWorld);
	CHECK(!flow.count);
	for (int i = 0; i < kFlowOpenings; i++)
		CHECK(!flow.opening[i].used);
}

static void Case(const char *const *rows, int n, const char *const *want)
{
	Load(rows, n);
	OwFlowOpen(&flow, &kWorld, ox, oy);
	Run();
	for (int y = 0; y < n; y++)
		if (memcmp(map[y], want[y], strlen(want[y]))) {
			printf("row %d: \"%.*s\" not \"%s\"\n", y, (int)strlen(want[y]), map[y], want[y]);
			CHECK(!"map");
		}
}
#define CASE(a, b) Case(a, (int)(sizeof(a) / sizeof(*a)), b)

static void Tests(void)
{
	static const char *const hole[] = {"#~~~#", "##o##", "#   #"}, *const holeW[] = {"#~~~#", "##~##", "#~~~#"};
	CASE(hole, holeW);
	static const char *const side[] = {"#~#####", "#~o    ", "#######"}, *const sideW[] = {"#~#####", "#~~~~~~", "#######"};
	CASE(side, sideW);
	// A U bend: up to the level of the pool, and no higher.
	static const char *const bend[] = {"#### #", "#~## #", "#~## #", "#~o# #", "##   #"},
		*const bendW[] = {"#### #", "#~##~#", "#~##~#", "#~~#~#", "##~~~#"};
	CASE(bend, bendW);
	static const char *const room[] = {"#~####", "#o   #", "#    #", "#    #", "######"},
		*const roomW[] = {"#~####", "#~~~~#", "#~~~~#", "#~~~~#", "######"};
	CASE(room, roomW);
	static const char *const dry[] = {"###", "#o ", "###"}, *const dryW[] = {"###", "#  ", "###"};
	CASE(dry, dryW);
	CHECK(!flow.count && !filled);

	// Onto lava: it turns to stone and the water stops there.
	static const char *const lava[] = {"#~###", "#~o##", "## ##", "##L##", "## ##", "#####"},
		*const lavaW[] = {"#~###", "#~~##", "##~##", "##S##", "## ##", "#####"};
	CASE(lava, lavaW);
	// Torches, plants and coins pop off.
	static const char *const loose[] = {"#~#####", "#~o!\"$#", "#######"}, *const looseW[] = {"#~#####", "#~~~~~#", "#######"};
	CASE(loose, looseW);
	// An open door is passed, and the door stays.
	static const char *const door[] = {"#~#####", "#~Do  #", "#######"}, *const doorW[] = {"#~#####", "#~D~~~#", "#######"};
	CASE(door, doorW);

	// The 1,500 limit, in a room of 62 x 60.
	memset(map, '#', sizeof(map)), memset(&flow, 0, sizeof(flow)), filled = 0;
	for (int y = 2; y < 62; y++)
		memset(map[y] + 1, ' ', 62);
	map[1][1] = '~';
	OwFlowOpen(&flow, &kWorld, 1, 2);
	Run();
	CHECK(filled == kFlowMost);

	// Nine openings at once: eight flow. Each a shaft of its own under a drop of water.
	memset(map, '#', sizeof(map)), memset(&flow, 0, sizeof(flow)), filled = 0;
	for (int i = 0; i < 9; i++) {
		map[1][2 * i + 1] = '~';
		map[2][2 * i + 1] = map[3][2 * i + 1] = ' ';
		OwFlowOpen(&flow, &kWorld, 2 * i + 1, 2);
	}
	CHECK(filled == 8 && map[2][17] == ' ');
	Run();
	CHECK(filled == 16);
	// Freed, so the ninth goes now.
	OwFlowOpen(&flow, &kWorld, 17, 2);
	CHECK(filled == 17);

	// The same state gives the same result twice.
	static char first[kH][kW + 1];
	static OwFlow saved;
	Load(room, 5);
	OwFlowOpen(&flow, &kWorld, ox, oy);
	OwFlowStep(&flow, &kWorld);
	saved = flow;
	memcpy(first, map, sizeof(map));
	Run();
	static char done[kH][kW + 1];
	memcpy(done, map, sizeof(map));
	flow = saved;
	memcpy(map, first, sizeof(map));
	Run();
	CHECK(!memcmp(done, map, sizeof(map)));
}

TEST_MAIN(Tests())
