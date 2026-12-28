// Surface groups (ticket 164). See ow_scene.h.
#include "ow_scene.h"
#include "ow_world.h"
#include "ow_rng.h"
#include <string.h>

typedef enum Kind { kHill, kCap, kLedge, kTree, kBlocks, kCoins, kArc, kBushes, kPlants } Kind;
// kCap and kLedge: x is the stalk's column, or kNoStalk. kTree: x is the trunk's. A tree or ledge with a layer is a grove's.
typedef struct Shape { uint8_t kind, layer; int l, r, top, x, base; } Shape;  // base: the row a tree stands on, 0 for the ground.
enum { kMaxShapes = 64, kNoStalk = INT32_MIN };

typedef struct Scene {
	uint64_t seed;
	int cell, x0, used, n, rolls, highest, rules;  // highest: the first row anything is painted on.
	int surf[kOwSceneW];
	Shape shape[kMaxShapes];
} Scene;

static int Roll(Scene *s, int n)
{
	return (int)(OwHash3(s->seed + 0x164A11u, s->cell, s->rolls++) % (uint32_t)n);
}

static int GroundRow(const Scene *s, int x) { return s->surf[x - s->x0]; }

static int HighestGround(const Scene *s, int l, int r)
{
	int row = GroundRow(s, l);
	for (int x = l + 1; x <= r; x++)
		if (GroundRow(s, x) < row) row = GroundRow(s, x);
	return row;
}

static void Add(Scene *s, Kind kind, int layer, int l, int r, int top, int x)
{
	if (s->n < kMaxShapes && l <= r)
		s->shape[s->n++] = (Shape){kind, layer, l, r, top, x, 0};
}

// The top of a shape over l..r, `rise` rows above the ground there and above row `from`, whichever is higher. It is
// within reach either way: from that ground, or from a shape at `from` that overlaps it.
static int Above(const Scene *s, int l, int r, int from, int rise)
{
	int ground = HighestGround(s, l, r);
	return (from < ground ? from : ground) - rise;
}

static int Rise(Scene *s) { return 3 + !Roll(s, 4); }

static int Hill(Scene *s, int layer, int l, int r, int from, int rise)
{
	int top = Above(s, l, r, from, rise);
	Add(s, kHill, layer, l, r, top, 0);
	return top;
}

enum { kGround = 1 << 20 };  // `from` when nothing is below but the ground.

// Meadow and sky mesas: broad plateaus, a lower one in front of a taller one. A stair to one side or a peak.
static void Plateaus(Scene *s, int l, int r)
{
	int w = r - l + 1, flip = Roll(s, 2), j = Roll(s, 3) - 1;
#define AT(a) (flip ? r - (a) : l + (a))
#define SPAN(a, b) (flip ? AT(b) : AT(a)), (flip ? AT(a) : AT(b))
	if (w < 9) {
		Hill(s, 0, l, r, kGround, 3);
	} else if (w < 18) {
		int top = Hill(s, 0, SPAN(0, w * 6 / 10), kGround, 3);
		Hill(s, 1, SPAN(w * 3 / 10, w - 1), top, Rise(s));
	} else if (Roll(s, 5) < 3) {
		int top = Hill(s, 0, SPAN(0, w * 5 / 10 + j), kGround, Rise(s));
		top = Hill(s, 1, SPAN(w * 3 / 10, w * 8 / 10), top, Rise(s));
		Hill(s, 2, SPAN(w * 6 / 10 + j, w - 1), top, 3);
	} else {
		int a = Hill(s, 0, l, l + w * 4 / 10 + j, kGround, 3);
		int b = Hill(s, 0, l + w * 7 / 10, r, kGround, 2 + Roll(s, 2));
		int top = Hill(s, 1, l + w * 2 / 10, l + w * 8 / 10, a > b ? a : b, 3);
		Hill(s, 2, l + w * 4 / 10 + j, l + w * 7 / 10 + j, top, Rise(s));
	}
}

// Desert: a stepped mesa, or a pair of low dunes.
static void Steps(Scene *s, int l, int r, int rise)
{
	int from = kGround, inset = 2 + Roll(s, 2);
	for (int i = 0; i < 3 && r - l >= 3; i++) {
		from = Hill(s, i, l, r, from, rise + (rise > 1 && i == 1));
		l += inset + (rise == 1 && Roll(s, 2)), r -= inset;
	}
}

static void Tree(Scene *s, int x, int half, int height)
{
	if (x - half < s->x0 || x + half >= s->x0 + kOwSceneW) return;
	Add(s, kTree, 0, x - half, x + half, GroundRow(s, x) - height, x);
}

static void Desert(Scene *s, int l, int r)
{
	int w = r - l + 1;
	if (w < 12) {
		Steps(s, l, r, w > 8 ? 2 : 1);
		return;
	}
	bool left = Roll(s, 2);
	int mesa = w * 6 / 10, dune = w - mesa - 4;
	Steps(s, left ? l : r - mesa + 1, left ? l + mesa - 1 : r, 2 + Roll(s, 2));
	if (dune >= 4) Steps(s, left ? r - dune + 1 : l, left ? r : l + dune - 1, 1);
	Tree(s, left ? l + mesa + 1 + Roll(s, 2) : r - mesa - 2, 2, 4);
}

// Snow: terraces that climb to one side and end in a cliff, with pines below it.
static void Terraces(Scene *s, int l, int r)
{
	int w = r - l + 1, flip = Roll(s, 2), pines = w >= 17 ? 6 : 0, from = kGround;
	int span = w - pines, n = span >= 13 ? 3 : span >= 8 ? 2 : 1;
	for (int i = 0; i < n; i++)
		from = Hill(s, i, SPAN(i * span / n, span - 1), from, 2 + (i ? Roll(s, 2) : 0));
	if (pines) Tree(s, AT(w - 3), 2, 4);
#undef SPAN
#undef AT
}

// Forest: tall trees with branches to climb by, and mossy mounds between them.
static void Woods(Scene *s, int l, int r)
{
	while (r - l >= 6) {
		int half = r - l >= 9 && Roll(s, 2) ? 3 : 2, x = l + half, levels = 1 + Roll(s, 2);
		int side = Roll(s, 2) ? 1 : -1, ground = GroundRow(s, x);
		// Each branch is 3 rows above the last, the first above the ground right under it; the crown is 3 above that.
		int from = kGround;
		for (int i = 0; i < levels; i++, side = -side) {
			int a = side > 0 ? x + 1 : x - half, b = side > 0 ? x + half : x - 1;
			from = Above(s, a, b, from, 3);
			Add(s, kLedge, 0, a, b, from, kNoStalk);
		}
		Tree(s, x, half, ground - from + 4);
		l = x + half + 2;
		int gap = Roll(s, 3) ? 0 : 5;
		if (gap && r - l >= gap) {
			Hill(s, 0, l, l + gap - 1, kGround, 2 + Roll(s, 2));
			l += gap + 1;
		}
	}
	if (r - l >= 3) Hill(s, 0, l, r, kGround, 2);
}

// Sky and night: caps or flowers on stalks, each a jump from the last.
static void Stalks(Scene *s, int l, int r, int widest)
{
	int step = 0, from = kGround;
	while (r - l >= 2) {
		int w = 3 + 2 * Roll(s, (widest - 1) / 2);
		while (l + w - 1 > r) w -= 2;
		int ground = HighestGround(s, l, l + w - 1);
		// Two up, then down again: the first is always reached from the ground.
		int top = step == 0 ? ground - 3 : step < 3 ? from - 2 - Roll(s, 2) : from + 2 + Roll(s, 2);
		if (top > ground - 2) top = ground - 3, step = 0;
		Add(s, kCap, 0, l, l + w - 1, top, l + w / 2);
		from = top;
		if (++step == 5) step = 0;
		l += w + 1 + Roll(s, 2);
	}
}

// Night: two mesas with a vine bridge between them, or a row of giant flowers.
static void NightGarden(Scene *s, int l, int r)
{
	int w = r - l + 1;
	if (w < 16 || Roll(s, 2)) {
		if (w < 9) Hill(s, 0, l, r, kGround, 3);
		else Stalks(s, l, r, 5);
		return;
	}
	int gap = 4 + Roll(s, 2), a = l + (w - gap) / 2 - 1, b = a + gap + 1;
	int row = Above(s, l, r, kGround, 3);
	// Both mesas share the row of the higher ground, so the bridge is level; a step leads up where that is too far.
	Add(s, kHill, 0, l, a, row, 0);
	Add(s, kHill, 0, b, r, row, 0);
	Add(s, kLedge, 0, a + 1, b - 1, row, kNoStalk);
	int left = Roll(s, 2), c = left ? l : b + 1, d = left ? a - 1 : r;
	int top = Hill(s, 1, c + 1, d, row, Rise(s));
	if (d - c > 6) Hill(s, 2, c + 3, d - 2, top, 3);
	for (int i = 0; i < 2; i++) {
		int from = i ? b : l, to = i ? r : a;
		for (int step = HighestGround(s, from, to) - 3; step - row > 0; step -= 3)
			Add(s, kCap, 0, from + 1, from + 3, step, from + 2);
	}
}

// Kingdom: round-shouldered pillars of three heights, side by side like organ pipes.
static void Pillars(Scene *s, int l, int r)
{
	int tier = 0, from = kGround;
	while (r - l >= 3) {
		int w = 6 + Roll(s, 3);  // So that two of one height never stand a single column apart.
		if (l + w - 1 > r) w = r - l + 1;
		int top = Hill(s, tier, l, l + w - 1, from, 3);
		int next = tier == 1 ? 2 * Roll(s, 2) : 1;
		from = next > tier ? top : top + 6;  // 3 above this one, or 3 below it.
		tier = next;
		l += w - 2;
	}
}

// Dressing: a block row over the highest place, coins over another or along the jump down, plants at the hills' feet.
static void Dress(Scene *s, int l, int r)
{
	int n = s->n, high = -1;
	for (int i = 0; i < n; i++) {
		const Shape *a = &s->shape[i];
		if (a->kind <= kTree && a->r - a->l >= 2 && (high < 0 || a->top < s->shape[high].top)) high = i;
	}
	if (high < 0) return;
	Shape top = s->shape[high];
	if (top.kind == kTree) top.l++, top.r--;
	if (Roll(s, 5) < 3) {
		int w = top.r - top.l < 4 ? 3 : 3 + Roll(s, 3), at = top.l + (top.r - top.l + 1 - w) / 2;
		Add(s, kBlocks, 0, at, at + w - 1, top.top - 4, 0);
	} else {
		Add(s, kCoins, 0, top.l + 1, top.r - 1 < top.l + 5 ? top.r - 1 : top.l + 5, top.top - 2, 0);
	}
	if (Roll(s, 2)) {
		bool right = top.r + 5 < s->x0 + kOwSceneW, left = top.l - 5 >= s->x0;
		if (right && (!left || Roll(s, 2))) Add(s, kArc, 0, top.r + 1, top.r + 5, top.top - 2, 1);
		else if (left) Add(s, kArc, 0, top.l - 5, top.l - 1, top.top - 2, -1);
	}
	for (int i = 0; i < n; i++) {
		Shape a = s->shape[i];
		if (a.kind == kHill && Roll(s, 3)) {
			int at = Roll(s, 2) ? a.l - 1 : a.r - 1 - Roll(s, 2), w = 1 + Roll(s, 3);
			if (at >= s->x0 && at + w <= s->x0 + kOwSceneW) Add(s, kBushes, 0, at, at + w - 1, 0, 0);
		}
		if (a.kind == kHill && a.r - a.l >= 4 && Roll(s, 2)) {
			int at = a.l + 1 + Roll(s, a.r - a.l - 2);
			Add(s, kPlants, Roll(s, 3), at, at, a.top - 1, 0);
		}
	}
	for (int i = 0; i < 3; i++) {
		int at = l + Roll(s, r - l + 1);
		Add(s, kPlants, Roll(s, 3), at, at, 0, 1);
	}
}

OwStyle OwStyleOf(uint64_t seed, int x)
{
	static const uint8_t style[kSurfaceFamilyCount] = {kStyleMeadow, kStyleForest, kStyleSky, kStyleNight, kStyleKingdom};
	OwGenVariant v = OwColumnVariant(seed, x);
	return v == kVariantDesert ? kStyleDesert : v == kVariantSnow ? kStyleSnow : (OwStyle)style[OwSurfaceBiome(seed, x)];
}

// Villages and shaft mouths stay clear, with 2 columns to spare.
static bool Clear(uint64_t seed, int x)
{
	int left;
	return !OwVillageSite(seed, x - 2, &left) && !OwVillageSite(seed, x + 2, &left) && !OwShaftNear(seed, x, 3);
}

// Wood within a short walk everywhere (ticket 192): lone trees on the ground that the groups leave free, never over
// anything, and after all else so that nothing older moves.
static bool RoomOnHill(const Scene *s, const Shape *hill, int n, int x)
{
	if (x - 2 < s->x0 || x + 2 >= s->x0 + kOwSceneW) return false;
	for (int i = 0; i < n; i++) {
		const Shape *a = &s->shape[i];
		if (a == hill || a->l > x + 2 || a->r < x - 2) continue;
		if (a->kind == kHill ? (a->top <= hill->top + 1 && a->top >= hill->top - 7) || (a->layer < hill->layer && a->top <= hill->top && a->l <= x && a->r >= x) :
		    a->kind >= kBushes ? a->l <= x && a->r >= x : a->kind < kBlocks || (a->top <= hill->top + 3 && a->top >= hill->top - 8)) return false;
	}
	return true;
}

static void Groves(Scene *s)
{
	static const uint8_t percent[kStyleCount] = {95, 45, 95, 95, 70, 75, 90};
	int n = s->n;
	for (int l = s->x0; l + 4 < s->x0 + kOwSceneW;) {
		int r = l + 4, x = l + 2, next = 0, top = GroundRow(s, x) - 4;
		bool room = !(l < 22 && r > 10) && HighestGround(s, l, r) > top + 2;  // Column 16: the start.
		for (int i = 0; i < n && !next; i++) {
			const Shape *a = &s->shape[i];
			bool low = a->kind >= kBushes;
			if (low ? a->l <= x && a->r >= x : a->l - 1 <= r && a->r + 1 >= l) next = low ? l + 1 : a->r + 2;
		}
		if (next) { l = next > l ? next : l + 1; continue; }
		for (int c = l; c <= r; c++) room &= Clear(s->seed, c);
		if (!room || Roll(s, 100) >= percent[OwStyleOf(s->seed, x)]) { l += room ? 3 : 1; continue; }
		if (Roll(s, 2)) {  // A tall one, with a branch to climb by.
			int side = Roll(s, 2) ? 1 : -1, a = side > 0 ? x + 1 : l, b = side > 0 ? r : x - 1;
			int branch = Above(s, a, b, kGround, 3);
			Add(s, kLedge, 1, a, b, branch, kNoStalk);
			top = branch - 4;
		}
		Add(s, kTree, 1, l, r, top, x);
		l = r + 2 + Roll(s, 3);
	}
	for (int i = 0; i < n; i++) {  // And on the hills.
		Shape hill = s->shape[i];
		if (hill.kind != kHill || hill.r - hill.l < 4) continue;
		int w = hill.r - hill.l - 3, from = Roll(s, w), take = Roll(s, 100), x = 0, at = 0;
		for (; at < w && !RoomOnHill(s, &s->shape[i], s->n, x = hill.l + 2 + (from + at) % w); at++) {}
		if (at == w || take >= percent[OwStyleOf(s->seed, x)] || s->n >= kMaxShapes) continue;
		Add(s, kTree, 1, x - 2, x + 2, hill.top - 4, x);
		s->shape[s->n - 1].base = hill.top;
	}
}

static void Build(Scene *s, uint64_t seed, int cell)
{
	s->rules = OwWorldRules(), s->seed = seed, s->cell = cell, s->x0 = cell * kOwSceneW;
	s->n = s->rolls = 0;
	for (int i = 0; i < kOwSceneW; i++)
		s->surf[i] = OwSurface2(seed, s->x0 + i);
	// At least 18 wide and at most 10 in: the open ground between two groups is never over 2 screens.
	int w = 18 + Roll(s, 15);
	if (OwStyleOf(seed, s->x0 + kOwSceneW / 2) == kStyleForest) w = 26 + Roll(s, 11);
	int room = 39 - w;
	int l = s->x0 + Roll(s, room < 11 ? room : 11), r = l + w - 1;
	while (l <= r) {  // A group that meets a region's edge, a village or a shaft is built as two.
		if (!Clear(seed, l)) { l++; continue; }
		int region = OwSurfaceRegion(seed, l), stop = l;
		while (stop < r && OwSurfaceRegion(seed, stop + 1) == region && Clear(seed, stop + 1)) stop++;
		int first = s->n;
		if (stop - l >= 4) {
			switch (OwStyleOf(seed, l)) {
			case kStyleDesert: Desert(s, l, stop); break;
			case kStyleSnow: Terraces(s, l, stop); break;
			case kStyleForest: Woods(s, l, stop); break;
			case kStyleSky: if (Roll(s, 3)) Stalks(s, l, stop, 7); else Plateaus(s, l, stop); break;
			case kStyleNight: NightGarden(s, l, stop); break;
			case kStyleKingdom: Pillars(s, l, stop); break;
			default: Plateaus(s, l, stop); break;
			}
			if (!first) Dress(s, l, stop);
		}
		l = stop + 2;
	}
	Groves(s);
	s->highest = kOwWorld2H;
	for (int i = 0; i < s->n; i++)
		if (s->shape[i].top && s->shape[i].top - 2 < s->highest) s->highest = s->shape[i].top - 2;
	s->used = 1;
}

// Memoize only pure generation results, as in ow_village.c.
static Scene *SceneAt(uint64_t seed, int cell)
{
	static OW_THREAD_LOCAL Scene cache[16];
	Scene *s = &cache[cell & 15];
	if (!s->used || s->seed != seed || s->cell != cell || s->rules != OwWorldRules()) Build(s, seed, cell);
	return s;
}

typedef struct Canvas { int x0, y0; uint8_t (*t)[kOwChunk]; } Canvas;

static uint8_t *TileAt(const Canvas *c, int x, int y)
{
	x -= c->x0, y -= c->y0;
	return (unsigned)x < kOwChunk && (unsigned)y < kOwChunk ? &c->t[y][x] : NULL;
}

static void Put(const Canvas *c, int x, int y, int tile)
{
	uint8_t *t = TileAt(c, x, y);
	// A stalk or a leaf never makes a hole in a place to stand.
	if (t && (*t == kMatAir || (OwHillBody(*t) && tile != kMatCoin))) *t = (uint8_t)tile;
}

// Rows from the crown's top: how many columns narrower than its half width.
static int CrownInset(OwStyle style, int half, int row)
{
	if (style == kStyleSnow) return row > half ? -1 : half - row;    // A pine: 1, 3, 5.
	if (style == kStyleDesert) return row > 1 ? -1 : !row;           // A palm.
	return row > 2 ? -1 : !row;
}

static void PaintShape(const Scene *s, const Shape *a, const Canvas *c)
{
	switch (a->kind) {
	case kHill:
		for (int x = a->l; x <= a->r; x++) {
			for (int y = a->top; y < GroundRow(s, x); y++) {
				uint8_t *t = TileAt(c, x, y);
				if (t) *t = (y == a->top ? kMatHillTop : kMatHill) + a->layer;
			}
		}
		break;
	case kCap:
	case kLedge:
		for (int x = a->l; x <= a->r; x++) Put(c, x, a->top, a->kind == kCap ? kMatCap : kMatLedge);
		if (a->x != kNoStalk)
			for (int y = a->top + 1; y < GroundRow(s, a->x); y++) Put(c, a->x, y, kMatStalk);
		break;
	case kTree: {
		OwStyle style = OwStyleOf(s->seed, a->x);
		int half = a->x - a->l, last = half;
		for (int row = 0, in; (in = CrownInset(style, half, row)) >= 0; row++) {
			for (int x = a->l + in; x <= a->r - in; x++) {
				int d = x < a->x ? a->x - x : x - a->x;
				Put(c, x, a->top + row, row && d <= half - last ? kMatLeaf : kMatLeafTop);
			}
			last = in;
		}
		for (int y = a->top + 1; y < (a->base ? a->base : GroundRow(s, a->x)); y++) Put(c, a->x, y, kMatWood);
		break;
	}
	case kBlocks:
		for (int x = a->l; x <= a->r; x++) Put(c, x, a->top, (x - a->l) & 1 ? kMatCoinBlock : kMatBrick);
		break;
	case kCoins:
		for (int x = a->l; x <= a->r; x++) Put(c, x, a->top, kMatCoin);
		break;
	case kArc: {  // The way down from a high place.
		static const int8_t drop[5] = {-1, -1, 0, 1, 3};
		for (int i = 0; i < 5; i++) {
			int x = a->x > 0 ? a->l + i : a->r - i, y = a->top + drop[i];
			if (y < GroundRow(s, x) - 1 && !OwShaftNear(s->seed, x, 1)) Put(c, x, y, kMatCoin);
		}
		break;
	}
	case kBushes:
	case kPlants: {
		int id = a->kind == kBushes ? kMatBush : kMatTuft + a->layer;
		for (int x = a->l; x <= a->r; x++)
			if (GroundRow(s, x) == GroundRow(s, a->l) && !OwShaftNear(s->seed, x, 2)) Put(c, x, a->top ? a->top : GroundRow(s, x) - 1, id);
		break;
	}
	}
}

bool OwGroveNear(uint64_t seed, int x, int y, OwGrove *out)
{
	enum { kNear = 3 };
	for (int at = x - 8; at <= x + 8; at += 8) {
		const Scene *s = SceneAt(seed, (at - (at < 0 ? kOwSceneW - 1 : 0)) / kOwSceneW);
		for (int i = 0; i < s->n; i++) {
			const Shape *a = &s->shape[i];
			if (a->kind != kTree || !a->layer) continue;
			int base = a->base ? a->base : GroundRow(s, a->x);
			if (x < a->l - kNear || x > a->r + kNear || y < a->top - kNear || y > base + kNear) continue;
			*out = (OwGrove){a->l, a->r, a->top, base};
			return true;
		}
	}
	return false;
}

void OwScenePaint(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk])
{
	Canvas c = {cx * kOwChunk, cy * kOwChunk, out};
	int x1 = c.x0 + kOwChunk - 1;
	for (int cell = (c.x0 - (c.x0 < 0 ? kOwSceneW - 1 : 0)) / kOwSceneW; cell * kOwSceneW <= x1; cell++) {
		const Scene *s = SceneAt(seed, cell);
		if (s->highest >= c.y0 + kOwChunk) continue;
		for (int layer = 2; layer >= 0; layer--)  // Back to front.
			for (int i = 0; i < s->n; i++)
				if (s->shape[i].kind == kHill && s->shape[i].layer == layer) PaintShape(s, &s->shape[i], &c);
		for (int i = 0; i < s->n; i++)
			if (s->shape[i].kind != kHill) PaintShape(s, &s->shape[i], &c);
	}
}
