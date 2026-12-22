// Original art in code for the surface scenery (ticket 164): dark outline, 3-4 tones, light from the upper left.
#include "ow_scene_draw.h"

#define RGB(r, g, b) (0x8000 | (r) | (g) << 5 | (b) << 10)  // 5 bits a channel.

enum { kNear = 16 };  // A distance from an edge that is not in this tile.

int OwSceneLook(uint64_t seed, int x, int id)
{
	if (!OwFoliage(id) && !(id >= kMatHillTop && id <= kMatPipe) && id != kMatStalk && id != kMatCap && id != kMatLedge && id != kMatWood)
		return id;
	return id + 256 * (OwStyleOf(seed, x) + 1);
}

static int Id(int look) { return look & 255; }
static int Scenery(int look) { return look >= 256; }

static uint32_t Hash(int x, int y)
{
	uint32_t h = (uint32_t)x * 0x1f123bb5u ^ (uint32_t)y * 0x5f356495u;
	h = (h ^ (h >> 16)) * 0x7feb352du;
	return h ^ (h >> 15);
}

static int Mod(int a, int n) { return (a % n + n) % n; }

static int Least(int a, int b) { return a < b ? a : b; }

// Distant hills fade toward the sky: 0..16 parts of it.
static uint16_t Fade(uint16_t c, int parts)
{
	static const int sky[3] = {20, 29, 30};
	int out = 0x8000;
	for (int i = 0; i < 3; i++) {
		int v = c >> (5 * i) & 31;
		out |= (v + (sky[i] - v) * parts / 16) << (5 * i);
	}
	return (uint16_t)out;
}

// ---- Hills ----

enum { kOutline, kCapLight, kCapMid, kCapDark, kLight, kMid, kDark, kSpot, kHillTones };

static const uint16_t kHillColors[kStyleCount][kHillTones] = {
	[kStyleMeadow] = {RGB(3, 9, 5), RGB(27, 31, 12), RGB(15, 27, 6), RGB(6, 18, 5), RGB(23, 27, 13), RGB(17, 23, 9), RGB(11, 18, 7), RGB(14, 20, 8)},
	[kStyleDesert] = {RGB(11, 5, 4), RGB(31, 29, 18), RGB(29, 23, 11), RGB(23, 14, 6), RGB(30, 22, 12), RGB(27, 16, 8), RGB(20, 10, 6), RGB(23, 12, 7)},
	[kStyleSnow] = {RGB(5, 8, 15), RGB(31, 31, 31), RGB(27, 30, 31), RGB(18, 24, 30), RGB(22, 27, 31), RGB(15, 21, 28), RGB(10, 15, 24), RGB(19, 25, 30)},
	[kStyleForest] = {RGB(4, 5, 3), RGB(20, 26, 7), RGB(11, 20, 5), RGB(5, 12, 4), RGB(18, 14, 8), RGB(13, 10, 6), RGB(9, 7, 5), RGB(10, 8, 5)},
	[kStyleSky] = {RGB(11, 5, 9), RGB(31, 31, 29), RGB(31, 27, 20), RGB(26, 17, 13), RGB(31, 25, 25), RGB(30, 18, 19), RGB(22, 11, 14), RGB(31, 27, 25)},
	[kStyleNight] = {RGB(5, 2, 10), RGB(31, 25, 30), RGB(30, 14, 23), RGB(20, 6, 18), RGB(19, 13, 27), RGB(13, 8, 21), RGB(8, 5, 15), RGB(17, 10, 25)},
	[kStyleKingdom] = {RGB(7, 6, 10), RGB(31, 31, 31), RGB(30, 29, 25), RGB(22, 19, 18), RGB(31, 30, 18), RGB(30, 25, 10), RGB(23, 16, 6), RGB(31, 28, 14)},
};

// The colour of a hill's body away from its edges.
static int BodyTone(int style, int x, int y)
{
	int h = (int)(Hash(x >> 4, y >> 4) & 0xffff), u = (x & 15) - (h & 7), v = (y & 15) - (h >> 3 & 7);
	switch (style) {
	case kStyleDesert: {  // Bands of rock.
		static const int8_t wave[8] = {0, 0, 1, 1, 1, 0, -1, -1};
		int band = (y + wave[x >> 2 & 7]) % 13;
		return band == 0 ? kDark : band == 1 ? kLight : band == 6 || band == 7 ? kSpot : kMid;
	}
	case kStyleSnow:  // Cracks and glints in the ice.
		if (h & 0x300) return kMid;
		return u + v == 7 ? kSpot : u + v == 8 && u < 5 ? kLight : kMid;
	case kStyleForest:  // Stones and roots in dark earth.
		return (y + (x >> 3)) % 11 == 0 && Hash(x >> 3, y) & 1 ? kDark : (unsigned)(u - 2) < 3 && (unsigned)(v - 2) < 2 ? kLight : kMid;
	case kStyleSky:  // A checkered mesa.
		return ((x >> 3) + (y >> 3)) & 1 ? kSpot : kMid;
	case kStyleNight:  // Specks of light.
		return (u == 3 && (unsigned)(v - 2) < 3) || (v == 3 && (unsigned)(u - 2) < 3) ? kSpot : h & 0x800 && u == 7 && v == 7 ? kCapLight : kMid;
	case kStyleKingdom:  // Broad stripes.
		return (x >> 2 & 3) == 0 ? kLight : (x >> 2 & 3) == 2 ? kSpot : kMid;
	default:  // Tufts in the turf.
		if (h & 0x100) return kMid;
		return (v == 4 && (unsigned)(u - 1) < 5) || (v == 3 && (u == 0 || u == 6)) ? kDark : v == 5 && (unsigned)(u - 1) < 5 ? kLight : kMid;
	}
}

// How far the top edge drops `edge` pixels in from a corner of radius n.
static int Round(int edge, int n)
{
	static const uint8_t curve[12] = {12, 9, 7, 5, 4, 3, 2, 2, 1, 1, 1, 0};
	int at = edge * 12 / n;
	return at > 11 ? 0 : curve[at] * n / 12;
}

static bool Same(int look, int layer) { return Scenery(look) && (Id(look) == kMatHill + layer || Id(look) == kMatHillTop + layer); }

// Hill `layer` itself, or a nearer one over it.
static bool Hides(int look, int layer) { return (OwHillTop(Id(look)) || OwHillBody(Id(look))) && (Id(look) - kMatHillTop) % 3 <= layer; }

// Whether hill `layer` ends beside (x, y) on the side of column x + d. A plant or a stalk in front of it hides the
// answer there, so the hill is looked for above and beyond it.
static bool Ends(OwTerrainCellFn cell, int x, int y, int d, int layer)
{
	for (int i = 1; i <= 4; i++) {
		int look = cell(x + i * d, y);
		if (Hides(look, layer)) return false;
		if (look == kMatAir || OwHillTop(Id(look)) || OwHillBody(Id(look))) return true;
		if (Hides(cell(x + i * d, y - 1), layer)) return false;
	}
	return true;
}

static uint16_t Hill(OwTerrainCellFn cell, int style, int layer, int wx, int wy)
{
	static const uint8_t radius[kStyleCount] = {8, 3, 5, 7, 4, 10, 13};
	static const uint8_t lip[8] = {6, 7, 7, 6, 5, 4, 4, 5}, icicle[8] = {5, 6, 9, 6, 5, 5, 7, 5};
	int tx = wx >> 4, ty = wy >> 4, x = wx & 15, y = wy & 15;
	bool top = Id(cell(tx, ty)) == kMatHillTop + layer;
	int left = Ends(cell, tx, ty, -1, layer) ? x : kNear, right = Ends(cell, tx, ty, 1, layer) ? 15 - x : kNear;
	int edge = Least(left, right);
	const uint16_t *c = kHillColors[style];
	int fade = layer * 3, tone;
	int depth = top ? y - Round(edge, radius[style]) : 99;
	int cap = style == kStyleSnow ? icicle[wx >> 1 & 7] : style == kStyleDesert ? 4 : style == kStyleKingdom ? 8 : lip[wx >> 1 & 7];
	if (depth < 0) return 0;
	if (!edge || !depth) tone = kOutline;
	else if (depth < cap) tone = depth < 3 || left < 3 ? kCapLight : depth == cap - 1 || right < 3 ? kCapDark : kCapMid;
	else if (depth == cap) tone = kDark;
	else tone = left < 3 ? kLight : right < 4 ? kDark : BodyTone(style, wx, wy);
	uint16_t color = c[tone];
	if (style == kStyleKingdom && layer && tone >= kLight) {  // One pastel a height.
		static const uint16_t pastel[2][4] = {
			{RGB(31, 24, 26), RGB(29, 17, 21), RGB(21, 10, 15), RGB(30, 20, 23)}, {RGB(24, 30, 31), RGB(15, 25, 30), RGB(9, 16, 24), RGB(19, 27, 31)}};
		color = pastel[layer - 1][tone - kLight];
		fade = 0;
	}
	return tone == kOutline ? Fade(color, fade / 2) : Fade(color, fade);
}

// The hill seen behind a tile that does not fill its cell, or 0.
static uint16_t HillBehind(OwTerrainCellFn cell, int wx, int wy, int front)
{
	int tx = wx >> 4, ty = wy >> 4, up = cell(tx, ty - 1), left = cell(tx - 1, ty);
	int right = cell(tx + 1, ty), beside[5] = {up, left, right, cell(tx - 1, ty - 1), cell(tx + 1, ty - 1)};
	bool hole = cell(tx, ty) == kMatAir;
	for (int layer = 2; layer > front; layer--) {
		int from = 0;
		for (int i = 4; i >= 0; i--)
			if (Same(beside[i], layer)) from = beside[i];
		// The hill over this tile goes on down behind it. Else, beside a hill but under the open sky is outside it, and
		// so is a gap, unless both sides are the same hill.
		if (!from || (OwHillTop(Id(up)) || OwHillBody(Id(up)) ? from != up : hole ? !Same(left, layer) || !Same(right, layer) : up == kMatAir))
			continue;
		return Hill(cell, (from >> 8) - 1, layer, wx, wy);
	}
	return 0;
}

// ---- Mushrooms, flowers, ledges, stalks ----

static uint16_t Cap(int style, int wx, int wy, int left, int right)
{
	static const uint16_t colors[4][3] = {  // Light, mid, dark.
		{RGB(31, 17, 15), RGB(28, 6, 7), RGB(18, 3, 8)}, {RGB(20, 30, 15), RGB(8, 23, 9), RGB(4, 14, 9)},
		{RGB(31, 27, 14), RGB(31, 18, 4), RGB(22, 9, 4)}, {RGB(23, 23, 31), RGB(13, 12, 29), RGB(7, 6, 19)}};
	int y = wy & 15, edge = Least(left, right), top = Round(edge, 16) * 3 / 4;
	const uint16_t *c = colors[style == kStyleKingdom ? 0 : Hash(wy >> 4, 164) % 4];
	if (style == kStyleNight) {  // A giant flower: a row of petals.
		static const uint8_t tip[8] = {4, 2, 1, 0, 0, 1, 2, 4};
		int petal = wx & 7;
		top = tip[petal] + (edge < 5 ? 5 - edge : 0);
		int bottom = edge < 6 ? 8 + edge : 13;
		if (y < top || y > bottom) return 0;
		if (y == top || y == bottom || !edge) return RGB(9, 3, 12);
		if (y > 10) return y == 11 ? RGB(12, 25, 9) : RGB(6, 16, 8);  // The green cup under them.
		if (y > 7) return (wx & 3) == 0 ? RGB(31, 31, 20) : RGB(31, 23, 5);
		return petal == 0 || petal == 7 ? RGB(22, 8, 21) : y < top + 3 ? RGB(31, 29, 31) : petal > 4 ? RGB(29, 14, 25) : RGB(31, 20, 28);
	}
	if (y < top || y > 13) return 0;
	if (y > 10) {  // The pale underside.
		if (edge < 3 + (y - 11)) return 0;
		return y == 13 || edge == 3 + (y - 11) ? RGB(10, 5, 7) : (wx & 3) ? RGB(30, 26, 20) : RGB(23, 17, 14);
	}
	if (y == top || !edge || (y == 10 && edge < 4)) return RGB(9, 3, 6);
	int u = Mod(wx, 14) - 6, v = y - 5;
	if (edge > 2 && u * u + v * v * 2 < 13) return u + v > 2 ? RGB(25, 24, 25) : RGB(31, 31, 30);
	return y < top + 3 && right > 4 ? c[0] : y > 8 || right < 4 ? c[2] : c[1];
}

static uint16_t Stem(int style, int wx, int wy, bool foot)
{
	int x = wx & 15, y = wy & 15;
	if (style == kStyleNight) {  // A flower's stalk, with a leaf now and then.
		int leaf = wy & 63;
		if (leaf < 8 && (leaf < 4 ? x > 9 && x < 15 - leaf / 2 : x > 9 && x < 17 - leaf)) return leaf == 0 || x == 14 ? RGB(2, 7, 5) : RGB(10, 24, 9);
		if (x < 6 || x > 9) return 0;
		return x == 6 || x == 9 ? RGB(2, 7, 5) : x == 7 ? RGB(15, 27, 11) : RGB(7, 18, 8);
	}
	int spread = foot && y > 11 ? (y - 11) / 2 : 0, l = 4 - spread, r = 11 + spread;
	if (x < l || x > r) return 0;
	if (x == l || x == r) return RGB(12, 7, 8);
	return x < l + 3 ? RGB(31, 30, 26) : x > r - 3 ? RGB(22, 16, 15) : (Hash(x, wy >> 2) & 7) ? RGB(29, 25, 20) : RGB(24, 19, 16);
}

static uint16_t Branch(int style, int wx, int wy, int left, int right)
{
	int y = wy & 15, edge = Least(left, right);
	if (style == kStyleNight) {  // A vine bridge, with leaves and beads below it.
		if (y < 5) return y == 0 || y == 4 ? RGB(3, 7, 6) : ((wx >> 1) + y) % 5 == 0 ? RGB(5, 14, 7) : y == 1 ? RGB(18, 29, 13) : RGB(10, 22, 9);
		int u = Mod(wx, 12), drop = 5 + (int)(Hash((wx - u) / 12, 5) % 3) * 2;
		if (u == 5 && y < drop) return RGB(5, 14, 7);
		return (unsigned)(u - 4) < 3 && (unsigned)(y - drop) < 3 ? (u == 5 && y == drop ? RGB(31, 31, 27) : RGB(31, 20, 27)) : 0;
	}
	// A log with moss on it.
	if (y > 7 || (edge < 1 && (y < 2 || y > 6))) return 0;
	if (edge < 1 || y == 7) return RGB(6, 3, 3);
	if (y < 3 + (wx >> 1 & 1)) return y == 0 ? RGB(5, 11, 4) : y == 1 ? RGB(21, 27, 8) : RGB(12, 20, 5);
	return edge < 4 && y < 7 ? RGB(27, 21, 13) : y == 6 ? RGB(11, 7, 4) : RGB(18, 11, 6);
}

static uint16_t Trunk(int wx, int wy, bool foot)
{
	int x = wx & 15, y = wy & 15, spread = foot && y > 9 ? (y - 8) / 3 : 0, l = 3 - spread, r = 12 + spread;
	if (x < l || x > r) return 0;
	if (x == l || x == r) return RGB(6, 3, 3);
	int groove = (int)(Hash(wx >> 1, wy >> 3) % 5);
	return x < l + 3 ? RGB(22, 14, 8) : x > r - 3 ? RGB(10, 6, 4) : groove == 0 ? RGB(11, 7, 4) : RGB(16, 10, 6);
}

static uint16_t Leaves(int style, int wx, int wy, const bool open[4] /* up, right, down, left */)
{
	static const uint8_t bump[8] = {2, 1, 0, 0, 0, 0, 1, 2}, scale[8] = {3, 1, 0, 0, 0, 0, 1, 3};
	static const uint16_t colors[3][4] = {  // Outline, dark, mid, light.
		{RGB(2, 7, 4), RGB(4, 14, 5), RGB(8, 21, 6), RGB(17, 28, 9)}, {RGB(2, 6, 7), RGB(3, 11, 10), RGB(6, 17, 13), RGB(13, 24, 18)},
		{RGB(4, 8, 3), RGB(8, 15, 4), RGB(15, 23, 5), RGB(25, 30, 10)}};
	int x = wx & 15, y = wy & 15, far = kNear;
	const uint16_t *c = colors[style == kStyleSnow ? 1 : style == kStyleDesert ? 2 : 0];
	int up = open[0] ? y - bump[wx & 7] : far, down = open[2] ? 15 - y - (style == kStyleForest ? bump[wx + 3 & 7] : bump[wx & 7] * 2) : far;
	int left = open[3] ? x - bump[wy & 7] : far, right = open[1] ? 15 - x - bump[wy & 7] : far;
	if (open[0] && open[3] && x + y < 6) return 0;
	if (open[0] && open[1] && 15 - x + y < 6) return 0;
	int in = Least(Least(up, down), Least(left, right));
	if (in < 0) return 0;
	if (!in) return c[0];
	if (style == kStyleSnow && up < 5 + (int)(Hash(wx >> 1, 3) & 1)) return up < 3 ? RGB(31, 31, 31) : RGB(23, 27, 31);
	int row = wy >> 3, p = (wx + (row & 1) * 4) & 7, q = wy & 7;
	bool lit = up < 7 || (left < 6 && down > 6);
	if (q == scale[p]) return down < 6 || right < 4 ? c[0] : c[1];
	if (q == scale[p] + 1 && p < 6) return lit ? c[3] : c[2];
	return down < 5 || right < 4 ? c[1] : lit && q < 5 ? c[3] : c[2];
}

static uint16_t Pipe(int style, int p, int y, bool rim)
{
	static const uint16_t colors[4][4] = {  // Outline, dark, mid, light.
		{RGB(1, 6, 2), RGB(2, 14, 4), RGB(5, 23, 6), RGB(22, 31, 16)}, {RGB(3, 5, 12), RGB(6, 11, 22), RGB(12, 19, 30), RGB(27, 30, 31)},
		{RGB(6, 2, 9), RGB(13, 5, 18), RGB(21, 11, 27), RGB(31, 24, 31)}, {RGB(10, 5, 2), RGB(20, 11, 3), RGB(29, 20, 5), RGB(31, 30, 18)}};
	const uint16_t *c = colors[style == kStyleSnow ? 1 : style == kStyleNight ? 2 : style == kStyleDesert ? 3 : 0];
	bool collar = rim && y < 13;
	int in = collar ? p : p - 2, last = collar ? 31 : 27;
	if (in < 0 || in > last) return 0;
	if (!in || in == last || (rim && (!y || y == 12)) ) return c[0];
	if (rim && y == 13) return c[1];
	if (rim && y == 1) return c[3];
	return in < 3 ? c[2] : in < 7 ? c[3] : in == 8 ? c[3] : in > last - 7 ? (in == last - 5 ? c[2] : c[1]) : c[2];
}

// ---- Plants ----

static uint16_t Bush(int style, int wx, int wy, int left, int right)
{
	static const uint16_t colors[kStyleCount][5] = {  // Outline, dark, mid, light, berries.
		{RGB(2, 9, 4), RGB(5, 17, 5), RGB(11, 25, 7), RGB(23, 31, 13), 0}, {RGB(9, 6, 3), RGB(15, 12, 4), RGB(21, 19, 7), RGB(29, 27, 13), 0},
		{RGB(4, 8, 13), RGB(6, 15, 15), RGB(10, 21, 19), RGB(31, 31, 31), 0}, {RGB(2, 6, 4), RGB(3, 12, 6), RGB(6, 18, 7), RGB(14, 25, 9), RGB(30, 7, 8)},
		{RGB(3, 9, 7), RGB(7, 19, 12), RGB(13, 27, 17), RGB(26, 31, 23), RGB(31, 25, 27)}, {RGB(4, 3, 10), RGB(6, 9, 17), RGB(9, 15, 22), RGB(17, 24, 29), RGB(31, 30, 15)},
		{RGB(2, 9, 4), RGB(5, 17, 5), RGB(11, 25, 7), RGB(23, 31, 13), RGB(31, 15, 19)}};
	static const uint8_t lobe[12] = {4, 2, 1, 0, 0, 0, 0, 0, 1, 2, 4, 6};
	const uint16_t *c = colors[style];
	int y = wy & 15, edge = Least(left, right), at = Mod(wx + 3, 12);
	int top = 4 + lobe[at] + Round(edge, 9) * 3 / 4;
	if (y < top) return 0;
	if (y == top || !edge) return c[0];
	if (c[4] && ((at == 3 && (y == 9 || y == 10)) || (at == 8 && (y == 12 || y == 13)))) return c[4];
	if (at > 9 && y < 12) return c[1];
	return y < top + 3 && at < 8 ? c[3] : y > 13 || right < 3 || at > 8 ? c[1] : (wx * 3 + wy * 5) % 11 == 0 ? c[1] : c[2];
}

enum { kFlower, kFern, kCactus, kToadstools, kTwig, kBulb, kGrass, kDaisies, kRocks, kSprites };

// o outline, d m l dark to light of the style's green, s stem; r p the bloom dark and light, w white, y yellow.
static const char kSprite[kSprites][12][17] = {
	[kFlower] = {"     ooo oo     ", "    orpoorpo    ", "    oppyypro    ", "     oyyyyo     ", "    orpyypro    ", "    opro opo    ", "     oos oo     ",
		"  oo   s   oo   ", " olmo  s  olmo  ", "  omdo s omdo   ", "   oomosomoo    ", "     oosoo      "},
	[kFern] = {"       oo       ", "  ooo olmo ooo  ", " ollmoolmoollmo ", "omooomolmomooomo", "oo ollmlmmdo  oo", "  olmoolmoomdo  ", " olmo olmo omdo ", " omo oolmoo omo ", "  o olmlmmdo o  ",
		"   olmoomoomdo  ", "   omo om omo   ", "    o  oo  o    "},
	[kCactus] = {"      oooo      ", "     olmmdo     ", " oo  olwmdo     ", "olmo olmmdo oo  ", "olmo olmmdoolmo ", "olmooolmwdoolmo ", "olmmmmlmmdoolmo ", " oommmlmmdmmmdo ",
		"   ooolwmdmmoo  ", "     olmmdoo    ", "     olmmdo     ", "     olmwdo     "},
	[kToadstools] = {"                ", "                ", "     oooo       ", "   oorpproo     ", "  orwwpppwro    ", "  owwpppppro oo ", "  orrppwwrroorpo", "   ooosssooorwpo", "     owso oorrro",
		"     owso  owso ", "     owso  owso ", "    oowsooooosoo"},
	[kTwig] = {"   w      w     ", "   oo w  wo  w  ", " w  ow  oow oo  ", " oo oo woo oow  ", "  oooo oow oo w ", "   ooo oo oo oo ", "    ooooo ooo   ", "     oooooo     ", "      oooo      ", "      oow       ", "     wwoowww    ", "   wwwwwwwwww   "},
	[kBulb] = {"      oooo      ", "     orppro     ", "    orpwwpro    ", "    orpwyppo    ", "    orppyppo    ", "     orppro     ", "      osso      ", "  oo   so    oo ", " olmo  so  oolmo", "  olmo soolmmdo ", "   olmosomddoo  ", "    ooosooo     "},
	[kGrass] = {"", "", "", "", "", "    o      o    ", "   olo oo olo   ", "  o lmoolo lmo  ", " olo mlomloml oo", "  olmomllmomoolo", "  olmmdmmdmmlmo ", "   omddmmddmmo  "},
	[kDaisies] = {"", "", "", "            ww  ", "   ww      wyyw ", "  wyyw  ww wyyw ", "  wyyw wyyw ww  ", "   ww  wyyw s   ", "    s   ww  s   ", "  l s l  s ls l ", "  mlsml mslmsml ", "  dmsmdmdsmdsmd "},
	[kRocks] = {"", "", "", "", "      oooo      ", "    oowwmmoo    ", "   owwmmmmmdo   ", "   owmmmmmddooo ", "  owmmmmmdddowmo", "  ommmmdmddddomd", "  ommddddddddomd", "   oooooooooooo "},
};

static uint16_t Plant(int style, int id, int wx, int wy)
{
	static const uint8_t which[kStyleCount][2][3] = {  // Tuft, plant; picked by column.
		{{kGrass, kDaisies, kRocks}, {kFlower, kFern, kFlower}}, {{kRocks, kGrass, kRocks}, {kCactus, kCactus, kCactus}},
		{{kRocks, kGrass, kTwig}, {kTwig, kTwig, kRocks}}, {{kGrass, kToadstools, kRocks}, {kFern, kFern, kToadstools}},
		{{kDaisies, kGrass, kDaisies}, {kFlower, kFlower, kFern}}, {{kGrass, kDaisies, kGrass}, {kBulb, kBulb, kFern}},
		{{kGrass, kDaisies, kToadstools}, {kFlower, kToadstools, kFlower}}};
	static const uint16_t green[4][4] = {  // Dark to light, then the outline.
		{RGB(5, 16, 5), RGB(10, 24, 7), RGB(22, 31, 12), RGB(2, 8, 4)}, {RGB(12, 15, 5), RGB(17, 21, 7), RGB(26, 28, 14), RGB(5, 7, 3)},
		{RGB(12, 17, 22), RGB(19, 24, 28), RGB(28, 31, 31), RGB(7, 8, 13)}, {RGB(6, 10, 17), RGB(10, 17, 22), RGB(19, 27, 27), RGB(4, 3, 10)}};
	static const uint16_t rock[3] = {RGB(12, 12, 15), RGB(19, 19, 21), RGB(28, 28, 28)};
	static const uint16_t bloom[4][2] = {{RGB(27, 5, 7), RGB(31, 14, 13)}, {RGB(28, 11, 22), RGB(31, 22, 28)}, {RGB(28, 17, 3), RGB(31, 26, 8)}, {RGB(14, 11, 28), RGB(22, 21, 31)}};
	int y = (wy & 15) - 4;
	if (y < 0) return 0;
	uint32_t h = Hash(wx >> 4, id);
	int sprite = which[style][id == kMatPlant][h % 3];
	const char *row = kSprite[sprite][y];
	if (!*row) return 0;
	const uint16_t *g = green[style == kStyleDesert && sprite != kCactus ? 1 : style == kStyleSnow ? 2 : style == kStyleNight ? 3 : 0];
	const uint16_t *b = bloom[style == kStyleNight ? 1 : sprite == kToadstools ? 0 : h >> 4 & 3];
	switch (row[wx & 15]) {
	case 'o': return sprite == kTwig ? RGB(11, 7, 7) : g[3];
	case 'd': return sprite == kRocks ? rock[0] : g[0];
	case 'm': return sprite == kRocks ? rock[1] : g[1];
	case 'l': return g[2];
	case 's': return sprite == kToadstools ? RGB(24, 19, 15) : g[0];
	case 'r': return b[0];
	case 'p': return b[1];
	case 'w': return sprite == kRocks ? rock[2] : RGB(31, 31, 30);
	case 'y': return RGB(31, 25, 5);
	default: return 0;
	}
}

int OwSceneDrawRun(OwTerrainCellFn cell, int wx, int wy, int n, uint16_t *out)
{
	int tx = wx >> 4, ty = wy >> 4, look = cell(tx, ty), id = Id(look), style = (look >> 8) - 1;
	if (look == kMatAir) {  // An old hole in a hill, from before there was one.
		if (!OwHillBody(Id(cell(tx, ty - 1))) && !OwHillTop(Id(cell(tx, ty - 1))) && !OwHillBody(Id(cell(tx - 1, ty)))) return 0;
	} else if (!Scenery(look)) {
		return 0;
	}
	bool open[4] = {0};
	bool leaf = id == kMatLeafTop || id == kMatLeaf;
	static const int8_t dx[4] = {0, 1, 0, -1}, dy[4] = {-1, 0, 1, 0};
	for (int i = 0; i < 4 && look; i++) {
		int beside = cell(tx + dx[i], ty + dy[i]);
		open[i] = leaf ? Id(beside) != kMatLeafTop && Id(beside) != kMatLeaf : beside != look;
	}
	int below = cell(tx, ty + 1), drawn = 0;
	for (int i = 0; i < n; i++) {
		int px = wx + i, x = px & 15, left = open[3] ? x : kNear, right = open[1] ? 15 - x : kNear, front = -1;
		uint16_t c = 0;
		if (OwHillTop(id) || OwHillBody(id)) {
			front = (id - kMatHillTop) % 3;
			c = Hill(cell, style, front, px, wy);
		} else if (id == kMatCap || id == kMatLedge) {
			c = id == kMatCap ? Cap(style, px, wy, left, right) : Branch(style, px, wy, left, right);
			if (!c && (wy & 15) > 8 && Id(below) == kMatStalk) c = Stem(style, px, wy, false);
		} else if (id == kMatStalk) {
			c = Stem(style, px, wy, !Scenery(below));
		} else if (id == kMatWood) {
			c = Trunk(px, wy, !Scenery(below));
		} else if (leaf) {
			c = Leaves(style, px, wy, open);
			if (!c && Id(below) == kMatWood) c = Trunk(px, wy, false);
		} else if (id == kMatPipe) {
			c = Pipe(style, open[1] ? x + 16 : x, wy & 15, open[0]);
		} else if (id == kMatBush) {
			c = Bush(style, px, wy, left, right);
		} else if (OwFoliage(id)) {
			c = Plant(style, id, px, wy);
		}
		if (!c) c = HillBehind(cell, px, wy, front);
		drawn |= c != 0;
		out[i] = c;
	}
	return look || drawn;
}
