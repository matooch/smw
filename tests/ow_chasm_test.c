#include "test.h"
#include "ow_biome.h"
#include "ow_chasm.h"
#include "ow_fort.h"
#include "ow_gen2.h"
#include "ow_village.h"
#include "ow_world.h"
#include <stdlib.h>
#include <string.h>

static uint64_t Seed(int i) { return 1234 + i * 7919ull; }

// The tile as the world will have it: the chasm's, else the ground's as the surface row says.
static int Tile(const OwChasm *c, uint64_t seed, int x, int y) {
	int t = OwChasmTile(c, seed, x, y);
	return t >= 0 ? t : y >= OwSurface2(seed, x) ? kMatStone : kMatAir;
}

static bool Holds(int t) { return t != kMatSpikes && (!OwPassable(t) || OwOneWay(t)); }
static bool Room(int t) { return OwPassable(t) && !OwOneWay(t) && t != kMatLava && t != kMatWater; }

static bool Stand(const OwChasm *c, uint64_t seed, int x, int y) {
	return Holds(Tile(c, seed, x, y)) && Room(Tile(c, seed, x, y - 1)) && Room(Tile(c, seed, x, y - 2)) &&
	       Room(Tile(c, seed, x, y - 3));
}

// Ticket 242: from one rim to the other over places to stand, with gaps of at most 5 columns and at most 4 rows up.
enum { kW = 64, kH = 24 };
static bool OwChasmCrossable(uint64_t seed, const OwChasm *c, int from, int to) {
	static uint8_t at[kW][kH], seen[kW][kH];
	static int queue[kW * kH];
	int x0 = c->left - 1, w = c->width + 2, y0 = c->rim - 14, head = 0, tail = 0;
	memset(seen, 0, sizeof(seen));
	for (int i = 0; i < w; i++)
		for (int j = 0; j < kH; j++)  // Down to the rows just under the rim: the floor and the way out do not count.
			at[i][j] = y0 + j <= c->rim + 2 && Stand(c, seed, x0 + i, y0 + j);
	for (int j = 0; j < kH; j++)
		if (at[from ? w - 1 : 0][j] && y0 + j == OwSurface2(seed, x0 + (from ? w - 1 : 0)))
			seen[from ? w - 1 : 0][j] = 1, queue[tail++] = (from ? w - 1 : 0) * kH + j;
	while (head < tail) {
		int i = queue[head] / kH, j = queue[head] % kH;
		head++;
		if (i == (to ? w - 1 : 0))
			return true;
		for (int a = i - 6; a <= i + 6; a++)
			for (int b = j - 4; b < kH; b++)
				if (a >= 0 && a < w && b >= 0 && at[a][b] && !seen[a][b])
					seen[a][b] = 1, queue[tail++] = a * kH + b;
	}
	return false;
}

static void Print(uint64_t seed, const OwChasm *c) {
	printf("floor %d style %d left %d width %d rim %d bottom %d\n", c->floor, c->style, c->left, c->width, c->rim, c->bottom);
	for (int y = c->rim - 8; y <= c->bottom + 2; y++) {
		for (int x = c->left - 4; x < c->left + c->width + 4; x++) {
			int t = Tile(c, seed, x, y);
			putchar(t == kMatAir ? '.' : t == kMatSpikes ? '^' : t == kMatLava ? '%' : t == kMatWater ? '~' : t == kMatLedge ? '=' :
			        t == kMatCoin ? 'o' : t == kMatCoinBlock ? '?' : t == kMatLeaf || t == kMatLeafTop ? '&' :
			        t == kMatCap ? 'T' : t == kMatStalk || t == kMatWood ? '|' : '#');
		}
		putchar('\n');
	}
}

// Ticket 241: a world with rules 0 has the ground it had; with rules 1 only chasm columns (and their border) differ.
static void Ground(void) {
	static uint8_t old[kOwChunk][kOwChunk], now[kOwChunk][kOwChunk];
	unsigned long long hash = 1469598103934665603ull;
	int changed = 0, outside = 0;
	for (int cx = -160; cx < 160; cx++)
		for (int cy = 0; cy < 16; cy++) {
			OwWorldSetRules(0);
			OwWorldChunk(1234, cx, cy, old);
			for (int i = 0; i < kOwChunk * kOwChunk; i++) hash = (hash ^ ((uint8_t *)old)[i]) * 1099511628211ull;
			if (cy > 7) continue;  // Below, the chambers have their own rows.
			OwWorldSetRules(1);
			OwWorldChunk(1234, cx, cy, now);
			for (int r = 0; r < kOwChunk; r++)
				for (int c = 0; c < kOwChunk; c++)
					if (old[r][c] != now[r][c])
						changed++, outside += !OwChasmAt(1234, cx * kOwChunk + c, NULL) && cy * kOwChunk + r < 180;
		}
	OwWorldSetRules(0);
	CHECK(hash == 0x1645edcedd5e3ebdull);  // Taken before the chasms went into the ground.
	CHECK(changed > 1000 && !outside);
}

// Ticket 243: chambers keep their distances and can be crossed from step to step.
static void Chambers(void) {
	int total = 0, columns = 0, tunnels = 0, rewards[3] = {0};
	for (int s = 0; s < 50; s++) {
		uint64_t seed = Seed(s);
		for (int region = -20; region < 20; region++) {
			OwChamber c;
			columns += kOwChamberRegion;
			if (!OwChamberIn(seed, region, &c)) continue;
			total++, rewards[c.reward]++, tunnels += c.tunnel > 0;
			CHECK(c.width >= 26 && c.width <= 40 && c.height >= 10 && c.height <= 14);
			CHECK(c.top >= 190 && c.top + c.height <= 400);
			CHECK(c.left >= region * kOwChamberRegion && c.left + c.width <= (region + 1) * kOwChamberRegion);
			for (int f = 0; f < OwFortCount(); f++) {
				const OwFortSite *at = OwFortSiteAt(seed, f);
				CHECK(at->x + OwFortDefAt(f)->w + 12 <= c.left || at->x - 12 >= c.left + c.width ||
				      at->y + OwFortDefAt(f)->h + 12 <= c.top || at->y - 12 >= c.top + c.height);
			}
			int depth;
			CHECK(OwDeepBiomeAt(seed, c.left - 12, c.top - 12, &depth) == kBiomeIdCount);
			// The same walk as over a chasm, in the chamber's own tiles.
			static uint8_t at[kW][kH], seen[kW][kH];
			static int queue[kW * kH];
			int head = 0, tail = 0, y0 = c.top - 1, w = c.width;
			memset(seen, 0, sizeof(seen));
			for (int i = 0; i < w; i++)
				for (int j = 0; j < kH; j++) {
					int y = y0 + j, x = c.left + i, t[4];
					for (int k = 0; k < 4; k++) {
						t[k] = OwChamberTile(&c, seed, x, y - k);
						if (t[k] < 0) t[k] = kMatStone;
					}
					at[i][j] = y <= c.step && Holds(t[0]) && Room(t[1]) && Room(t[2]) && Room(t[3]);
				}
			seen[0][c.step - y0] = 1, queue[tail++] = c.step - y0;
			CHECK(at[0][c.step - y0] && at[w - 1][c.step - y0]);
			bool there = false;
			while (head < tail) {
				int i = queue[head] / kH, j = queue[head] % kH;
				head++;
				there |= i == w - 1;
				for (int a = i - 6; a <= i + 6; a++)
					for (int b = j - 4; b < kH; b++)
						if (a >= 0 && a < w && b >= 0 && at[a][b] && !seen[a][b]) seen[a][b] = 1, queue[tail++] = a * kH + b;
			}
			CHECK(there);
		}
	}
	CHECK(total && columns / total >= 250 && columns / total <= 600);
	printf("%d chambers, one per %d columns, %d with a tunnel; coins %d ore %d chest %d\n", total, columns / (total ? total : 1),
	       tunnels, rewards[0], rewards[1], rewards[2]);
}

static void Run(void) {
	int total = 0, columns = 0, floors[3] = {0}, styles[8] = {0}, shown = 0;
	for (int s = 0; s < 50; s++) {
		uint64_t seed = Seed(s);
		int first = OwNearestVillageStart(seed, 16);
		for (int region = -29; region < 29; region++) {
			OwChasm c, d;
			columns += kOwChasmRegion;
			if (!OwChasmIn(seed, region, &c)) continue;
			total++, floors[c.floor]++, styles[c.style & 7]++;
			int right = c.left + c.width - 1;
			CHECK(c.left - kOwChasmBorder >= region * kOwChasmRegion && right + kOwChasmBorder < (region + 1) * kOwChasmRegion);
			CHECK(c.hard ? c.width >= 18 && c.width <= 36 : c.width >= 14 && c.width <= 22);
			CHECK(c.bottom - c.rim >= 20 && c.bottom - c.rim <= 28);
			CHECK(!(c.left - 120 <= 0 && right + 120 >= 0) && !(c.left - 120 <= first && right + 120 >= first));
			CHECK(abs(OwSurface2(seed, c.left - 1) - OwSurface2(seed, right + 1)) <= 4);
			for (int x = c.left - 24; x <= right + 24; x++) CHECK(!OwVillageAt(seed, x).count);
			CHECK(!OwShaftNear(seed, c.left + c.width / 2, c.width / 2 + 20));
			for (int f = 0; f < OwFortCount(); f++) {
				const OwFortSite *at = OwFortSiteAt(seed, f);
				CHECK(at->x + OwFortDefAt(f)->w + 24 < c.left || at->x - 24 > right);
			}
			for (int x = c.left - 4; x <= right + 4; x++)
				CHECK(OwChasmAt(seed, x, &d) && d.left == c.left);
			// The way out: from the floor to the rim in steps of at most 4 rows, on one wall.
			int last = c.bottom + 1;
			for (int y = c.bottom - 1; y > c.rim; y--)
				for (int x = c.left; x <= right; x++)
					if (OwChasmTile(&c, seed, x, y) == kMatLedge && (x <= c.left + 3 || x >= right - 3)) {
						CHECK(last - y <= 4);
						last = y;
						break;
					}
			CHECK(last - c.rim <= 4);
			// Every gap, width and rise of the crossing.
			int edge = c.left, high = OwSurface2(seed, c.left - 1);
			for (int i = 0; i < c.places; i++) {
				CHECK(c.x[i] - edge <= 5 && c.x[i] > edge && c.w[i] >= 2 && abs(c.y[i] - high) <= 4);
				edge = c.x[i] + c.w[i], high = c.y[i];
			}
			CHECK(right + 1 - edge <= 5 && abs(OwSurface2(seed, right + 1) - high) <= 4);
			bool over = OwChasmCrossable(seed, &c, 0, 1) && OwChasmCrossable(seed, &c, 1, 0);
			if (!over) Print(seed, &c);
			CHECK(over);
			if (s == 0 && getenv("OW_CHASM_PRINT") && !(shown >> c.floor & 1))
				shown |= 1 << c.floor, Print(seed, &c);
		}
	}
	CHECK(total && columns / total >= 350 && columns / total <= 700);
	CHECK(floors[0] && floors[1] && floors[2]);
	printf("%d chasms, one per %d columns; spikes %d lava %d water %d; styles %d %d %d %d %d %d %d\n", total, columns / (total ? total : 1),
	       floors[0], floors[1], floors[2], styles[0], styles[1], styles[2], styles[3], styles[4], styles[5], styles[6]);
}
// Ticket 280: no plant hangs in the air where a chamber has dug away what held it.
static void Plants(void) {
	OwWorldSetRules(kOwRulesNow);
	for (uint64_t seed = 1; seed <= 12; seed++)
		for (int region = -8; region < 8; region++) {
			OwChamber c;
			if (!OwChamberIn(seed, region, &c)) continue;
			for (int x = c.left - 25; x < c.left + c.width + 25; x++)
				for (int y = 161; OwInWorld(x) && y < 415; y++)
					CHECK(!OwFoliage(OwGenTile(seed, x, y)) || OwChamberTile(&c, seed, x, y + 1) != kMatAir ||
					      OwGenTile(seed, x, y + 1) != kMatAir || OwGenTile(seed, x, y - 1) != kMatAir);
		}
	OwWorldSetRules(0);
}
TEST_MAIN((Run(), Chambers(), Ground(), Plants()))
