// Chasms (tickets 240-242). See ow_chasm.h.
#include "ow_chasm.h"
#include "ow_biome.h"
#include "ow_fort.h"
#include "ow_rng.h"
#include "ow_scene.h"
#include "ow_village.h"
#include "ow_well.h"
#include "ow_world.h"
#include <stdlib.h>

enum { kKeepStart = 120, kKeepClear = 24, kTries = 8, kStart = 16, kLean = 2 };

// Nothing here may ask for a generated chunk that holds chasms: villages, forts and wells are all made without them.
static bool Taken(uint64_t seed, int l, int r) {
	static OW_THREAD_LOCAL uint64_t first_seed;
	static OW_THREAD_LOCAL int first, width;
	static OW_THREAD_LOCAL bool known;
	if (!known || first_seed != seed || width != OwWorldWidth(OwWorldRules()))
		first = OwNearestVillageStart(seed, kStart), first_seed = seed, width = OwWorldWidth(OwWorldRules()), known = true;
	int a = l - kKeepClear, b = r + kKeepClear, left;
	if ((l - kKeepStart <= 0 && r + kKeepStart >= 0) || (l - kKeepStart <= first && r + kKeepStart >= first))
		return true;
	for (int x = a; x <= b + 3; x += 4)
		if (OwVillageSite(seed, x < b ? x : b, &left))
			return true;
	if (OwShaftNear(seed, (a + b) / 2, (b - a + 1) / 2))
		return true;
	for (int f = 0; f < OwFortCount(); f++) {
		const OwFortSite *s = OwFortSiteAt(seed, f);
		// The sheet with its apron, beanstalk, yard and stump.
		int lo = s->x - 16 < s->stump - 8 ? s->x - 16 : s->stump - 8;
		int hi = s->x + OwFortDefAt(f)->w + 8 > s->stump + 8 ? s->x + OwFortDefAt(f)->w + 8 : s->stump + 8;
		if (hi >= a && lo <= b)
			return true;
	}
	for (int region = OwSurfaceRegion(seed, a); region <= OwSurfaceRegion(seed, b); region++) {
		int well = OwWellInRegion(seed, region);
		if (well >= a && well <= b)
			return true;
	}
	return false;
}

static int Span(uint64_t h, int lo, int hi) { return lo + (int)(h % (unsigned)(hi - lo + 1)); }

// Widths and gaps that add up to the hole: easy places are 4-5 wide with gaps of 3-4, hard ones 2-3 with 4-5. A column
// more or less where the sum cannot be made; a gap is never over 5.
static void Plan(OwChasm *c, uint64_t seed, int left_row, int right_row, int low) {
	int wlo = c->hard ? 2 : 4, whi = wlo + 1, glo = c->hard ? 4 : 3, n = 1;
	while (n < kOwChasmPlaces && n * whi + (n + 1) * 5 < c->width)
		n++;
	while (n * wlo + (n + 1) * glo > c->width && wlo > 2)
		wlo--;
	int w[kOwChasmPlaces], g[kOwChasmPlaces + 1], sum = 0;
	for (int i = 0; i < n; i++)
		w[i] = wlo, sum += wlo;
	for (int i = 0; i <= n; i++)
		g[i] = glo, sum += glo;
	for (int round = 0; sum < c->width && round < 64; round++) {
		int i = (int)(OwHash3(seed + 243, c->left, round) % (unsigned)(2 * n + 1));
		if (i < n && w[i] < whi)
			w[i]++, sum++;
		else if (i >= n && g[i - n] < 5)
			g[i - n]++, sum++;
		else if (round > 32)
			for (int k = 0; k <= n && sum < c->width; k++)
				if (g[k] < 5) g[k]++, sum++;
	}
	int x = c->left, y = left_row, high = (left_row < right_row ? left_row : right_row) - 3;
	for (int i = 0; i < n; i++) {
		x += g[i];
		int step = c->hard ? 3 : 1;
		y += Span(OwHash3(seed + 244, c->left, i), -step, step);
		// Never out of reach of the far rim, nor far above or under the two.
		int reach = 3 * (n - i);
		if (y < right_row - reach) y = right_row - reach;
		if (y > right_row + reach) y = right_row + reach;
		if (y < high) y = high;
		if (y > low) y = low;
		c->x[i] = x, c->w[i] = (uint8_t)w[i], c->y[i] = y;
		x += w[i];
	}
	c->places = (uint8_t)n;
}

static bool Make(uint64_t seed, int region, OwChasm *c) {
	int base = region * kOwChasmRegion;
	for (int t = 0; t < kTries; t++) {
		uint32_t h = OwHash3(seed + 240, region, t), k = OwHash3(seed + 241, region, t);
		int far = base + kOwChasmRegion / 2;
		bool hard = abs(far) > 800;
		int width = hard ? Span(h, 18, 36) : Span(h, 14, 22);
		int left = base + Span(h >> 8, 8, kOwChasmRegion - width - 8);
		int a = OwSurface2(seed, left - 1), b = OwSurface2(seed, left + width);
		if (abs(a - b) > 4 || Taken(seed, left, left + width - 1))
			continue;
		*c = (OwChasm){.left = left, .width = width, .rim = a > b ? a : b, .hard = hard};
		c->bottom = c->rim + Span(k, 20, 28);
		c->floor = (k >> 8) % 4 == 0 ? kChasmWater : (k >> 10) & 1 ? kChasmLava : kChasmSpikes;
		c->style = (uint8_t)OwStyleOf(seed, left + width / 2);
		Plan(c, seed, a, b, c->rim + 2);
		return true;
	}
	return false;
}

static OW_THREAD_LOCAL struct { uint64_t seed; int region; uint8_t valid, found; OwChasm c; } g_cache[16];
static OW_THREAD_LOCAL struct { uint64_t seed; int region; uint8_t valid, found; OwChamber c; } g_chambers[16];

static void ForgetChambers(void) {
	for (int i = 0; i < 16; i++)
		g_chambers[i].valid = 0;
}

void OwChasmForget(void) {
	ForgetChambers();
	for (int i = 0; i < 16; i++)
		g_cache[i].valid = 0;
}

bool OwChasmIn(uint64_t seed, int region, OwChasm *out) {
	int i = region & 15;
	if (!g_cache[i].valid || g_cache[i].seed != seed || g_cache[i].region != region) {
		OwChasm c = {0};
		bool found = Make(seed, region, &c);
		g_cache[i].c = c, g_cache[i].found = found, g_cache[i].seed = seed, g_cache[i].region = region, g_cache[i].valid = 1;
	}
	if (g_cache[i].found && out)
		*out = g_cache[i].c;
	return g_cache[i].found;
}

bool OwChasmAt(uint64_t seed, int x, OwChasm *out) {
	int region = x / kOwChasmRegion - (x % kOwChasmRegion < 0);
	OwChasm c;
	if (!OwChasmIn(seed, region, &c) || x < c.left - kOwChasmBorder || x >= c.left + c.width + kOwChasmBorder)
		return false;
	if (out)
		*out = c;
	return true;
}

bool OwChasmOpen(uint64_t seed, int x) {
	OwChasm c;
	return OwWorldRules() >= 1 && OwChasmAt(seed, x, &c) && x >= c.left && x < c.left + c.width;
}

// How far the wall at column offset `side` has leaned in at row y: none near the rim, up to kLean.
static int Lean(const OwChasm *c, uint64_t seed, int side, int y) {
	int deep = y - c->rim - 4;
	if (deep <= 0)
		return 0;
	int lean = (deep + (int)(OwHash3(seed + 242, c->left + side, y / 3) % 5)) / 7;
	return lean > kLean ? kLean : lean;
}

// Ticket 242: the places to stand and what holds them up, the coins over the jumps. -1 where there is none.
static int Crossing(const OwChasm *c, uint64_t seed, int x, int y) {
	for (int i = 0; i < c->places; i++) {
		int l = c->x[i], w = c->w[i], top = c->y[i];
		uint32_t h = OwHash3(seed + 245, c->left, i);
		bool over = x >= l && x < l + w;
		if (over && y == top - 4 && !(h % 3) && x == l + w / 2)
			return kMatCoinBlock;
		// A line of coins over the jump to this place.
		if (x < l && x >= l - (i ? l - c->x[i - 1] - c->w[i - 1] : l - c->left) && y == top - 3 && (int)((h >> 8) % c->places) <= 1)
			return kMatCoin;
		if (y < top)
			continue;
		bool middle = x == l + w / 2;
		switch (c->style) {
		case kStyleDesert:
		case kStyleSnow:
			// A pillar. Over a pool its foot is open, so that a swimmer gets past.
			if (over && y <= c->bottom + 1 && !(c->floor == kChasmWater && y > c->bottom - 3 && y <= c->bottom))
				return c->style == kStyleSnow ? kMatIce : kMatStone;
			break;
		case kStyleNight:
			if (over && y == top) return kMatCap;
			if (middle && y <= c->bottom) return kMatStalk;
			break;
		case kStyleSky:
		case kStyleKingdom:
			if (over && y == top) return kMatLedge;
			break;
		default:
			if (over && y == top) return kMatLeafTop;
			if (over && y == top + 1) return kMatLeaf;
			if (middle && y <= c->bottom) return kMatWood;
			break;
		}
	}
	return -1;
}

int OwChasmTile(const OwChasm *c, uint64_t seed, int x, int y) {
	int right = c->left + c->width;
	if (x < c->left - kOwChasmBorder || x >= right + kOwChasmBorder || y > c->bottom + 2)
		return -1;
	if (x < c->left || x >= right) {
		// Beside the hole: stone around the floor, and nothing solid in the way at the rim.
		if (y >= c->bottom - 3 && x >= c->left - 2 && x < right + 2)
			return kMatStone;
		int surf = OwSurface2(seed, x);
		return y < surf && y >= surf - 8 ? kMatAir : -1;
	}
	int l = c->left + Lean(c, seed, 0, y), r = right - Lean(c, seed, 1, y);
	if (y > c->bottom)
		return kMatStone;
	int t = Crossing(c, seed, x, y);
	// The way out: a ledge two wide every 3 rows up one wall.
	bool left_wall = OwHash3(seed + 246, c->left, 0) & 1;
	if (y > c->rim && y < c->bottom && (y - c->rim) % 3 == 0 && (left_wall ? x >= l && x < l + 2 : x >= r - 2 && x < r))
		return kMatLedge;
	if (t >= 0)
		return t;
	if (x < l || x >= r)
		return y >= c->bottom - 3 ? kMatStone : -1;
	if (c->floor == kChasmSpikes)
		return y == c->bottom ? kMatSpikes : kMatAir;
	if (y >= c->bottom - 2)
		return c->floor == kChasmLava ? kMatLava : kMatWater;
	return kMatAir;
}

// ---- Ticket 243: chambers underground with something to cross for.

enum { kChamberTop = 190, kChamberEnd = 400, kApart = 12, kTunnel = 24 };

// The room and its margin must miss the strongholds, the outposts and the biome pockets. (A star well is at the surface.)
static bool ChamberTaken(uint64_t seed, int l, int t, int r, int b) {
	l -= kApart, t -= kApart, r += kApart, b += kApart;
	for (int f = 0; f < OwFortCount(); f++) {
		const OwFortSite *s = OwFortSiteAt(seed, f);
		const OwFortDef *d = OwFortDefAt(f);
		if (s->x - 16 <= r && s->x + d->w + 8 >= l && s->y - 16 <= b && s->y + d->h + 8 >= t)
			return true;
		if (s->stump - 8 <= r && s->stump + 8 >= l && t <= s->y + d->entry && b >= s->ground - 8)
			return true;
	}
	for (int x = l; x <= r; x += 4) {
		OwVillage v = OwOutpostAt(seed, x);
		if (v.count && v.floor - 7 <= b && v.floor + 2 >= t)
			return true;
	}
	for (int y = t; y < b + 8; y += 8)
		for (int x = l; x < r + 8; x += 8) {
			int depth;
			if (OwDeepBiomeAt(seed, x < r ? x : r, y < b ? y : b, &depth) != kBiomeIdCount)
				return true;
		}
	return false;
}

static bool MakeChamber(uint64_t seed, int region, OwChamber *c) {
	for (int n = 0; n < kTries; n++) {
		uint32_t h = OwHash3(seed + 247, region, n), k = OwHash3(seed + 248, region, n);
		int width = Span(h, 26, 40), height = Span(h >> 8, 10, 14);
		int left = region * kOwChamberRegion + Span(h >> 12, 4, kOwChamberRegion - width - 4);
		int top = Span(k, kChamberTop, kChamberEnd - height);
		if (ChamberTaken(seed, left, top, left + width - 1, top + height - 1))
			continue;
		*c = (OwChamber){.left = left, .top = top, .width = width, .height = height};
		c->lava = (k >> 16) & 1, c->reward = (uint8_t)((k >> 17) % 3), c->far_right = (k >> 20) & 1;
		c->step = top + height - 4;
		c->way = (OwChasm){.left = left + 3, .width = width - 6, .rim = c->step, .hard = abs(left) > 800};
		Plan(&c->way, seed, c->step, c->step, c->step);
		// The tunnel: from the near end to the first cave within reach, at the height of the safe step.
		int x = c->far_right ? left - 1 : left + width, dx = c->far_right ? -1 : 1;
		for (int d = 0; d < kTunnel; d++)
			if (OwCavern(seed, x + d * dx, c->step - 2)) {
				c->tunnel = (int8_t)(d + 1);
				break;
			}
		return true;
	}
	return false;
}

bool OwChamberIn(uint64_t seed, int region, OwChamber *out) {
	int i = region & 15;
	if (!g_chambers[i].valid || g_chambers[i].seed != seed || g_chambers[i].region != region) {
		OwChamber c = {0};
		bool found = MakeChamber(seed, region, &c);
		g_chambers[i].c = c, g_chambers[i].found = found, g_chambers[i].seed = seed, g_chambers[i].region = region;
		g_chambers[i].valid = 1;
	}
	if (g_chambers[i].found && out)
		*out = g_chambers[i].c;
	return g_chambers[i].found;
}

int OwChamberTile(const OwChamber *c, uint64_t seed, int x, int y) {
	int right = c->left + c->width, floor = c->top + c->height - 1, step = c->step;
	// The end with the reward, counted outwards: 0 is the last column inside.
	int far = c->far_right ? x - (right - 1) : c->left - x, near = c->far_right ? c->left - x : x - (right - 1);
	if (x < c->left || x >= right) {
		if (c->reward == kChamberOre && far >= 1 && far <= 2 && y >= step - 3 && y < step && !(far == 2 && y == step - 3)) {
			int deep = y + (int)(OwHash3(seed + 249, x, y) & 15);
			return deep < 260 ? kMatIron : deep < 340 ? kMatSilver : OwHash3(seed + 250, x, y) & 1 ? kMatGold : kMatGem;
		}
		if (near >= 1 && near <= c->tunnel && y >= step - 3 && y < step)
			return kMatAir;
		// Stone holds the lava in and carries the floor.
		if (x >= c->left - 1 && x <= right && y >= floor - 1 && y <= floor + 2)
			return kMatStone;
		return near >= 1 && near <= c->tunnel && y == step ? kMatStone : -1;
	}
	if (y < c->top || y > floor + 2)
		return -1;
	if (y > floor)
		return kMatStone;
	int inset = x - c->left < right - 1 - x ? x - c->left : right - 1 - x;
	bool far_end = c->far_right ? x >= right - 3 : x < c->left + 3;
	if (inset < 3 && y >= step)
		return kMatStone;  // The two safe steps.
	if (far_end && inset == 1) {
		if (c->reward == kChamberCoins && y == step - 4)
			return kMatCoinBlock;
		if (c->reward == kChamberChest && y == step - 1)
			return kMatChest;
	}
	for (int i = 0; i < c->way.places; i++)
		if (x >= c->way.x[i] && x < c->way.x[i] + c->way.w[i] && y >= c->way.y[i]) {
			if (i & 1)
				return kMatStone;  // A block of stone from the floor up,
			if (y == c->way.y[i])
				return kMatLedge;  // or a ledge.
		}
	// One rope from the ceiling, in the gap before a ledge.
	int rope = c->way.places > 2 ? c->way.x[2] - 1 : c->way.places ? c->way.x[0] - 2 : c->left + c->width / 2;
	if (x == rope && y < step)
		return kMatRope;
	if (c->lava && y >= floor - 1)
		return kMatLava;
	if (!c->lava && y == floor)
		return kMatSpikes;
	return kMatAir;
}
