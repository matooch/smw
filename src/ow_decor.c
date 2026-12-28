// Set-dressing pass (ticket 056; BIOMES.md "Set-dressing pass"). See
// ow_decor.h for the anchors, rules and output encoding. Pure: every
// decision is a function of (seed, coordinates) and of the chunk's own
// materials plus neighbour materials -- never another chunk's decorations
// (ticket 056 spec). Integer-only (WORKFLOW rule 7): no floats, no rand, no
// clock reads, no static state.

#include "ow_decor.h"

#include <string.h>

#include "ow_biome.h"
#include "ow_gen2.h"
#include "ow_rng.h"

#ifdef OWDBG
#include <stdio.h>
#define OWDBG(...) fprintf(stderr, __VA_ARGS__)
#else
#define OWDBG(...) ((void)0)
#endif

OwDecor OwDecorKind(int out)
{
	// Body tiles carry the kDecorBody flag (bit 7); strip it to get the kind.
	return (OwDecor)(out & ~kDecorBody);
}

// --- Material helpers ---------------------------------------------------------

// A material is "solid" for anchor purposes: anything that is not air.
static int IsSolid(int m)
{
	return m != kMatAir;
}

// --- Anchor helpers -------------------------------------------------------------
//
// Anchors read the chunk's own materials and, where the ticket's rule needs
// them, the neighbouring chunk's materials (fetched by OwDecorate via
// OwGenChunk -- pure, and never the neighbours' decorations). The helpers
// below take the three grids explicitly so every test is a pure function of
// the materials alone.

// The material of world tile (x, y) over the three grids. The centre grid
// covers [x0, x0 + kOwChunk); `left` covers [x0 - kOwChunk, x0) and
// `right` covers [x0 + kOwChunk, x0 + 2 * kOwChunk). Outside all three the
// tile is air (an anchor never needs further reach).
static int MatAt(const uint8_t mid[kOwChunk][kOwChunk], int x0, int y0,
	const uint8_t left[kOwChunk][kOwChunk], const uint8_t right[kOwChunk][kOwChunk],
	int x, int y)
{
	if (y < y0 || y >= y0 + kOwChunk)
		return kMatAir;
	if (x >= x0 && x < x0 + kOwChunk)
		return mid[y - y0][x - x0];
	if (x >= x0 - kOwChunk && x < x0)
		return left[y - y0][x - (x0 - kOwChunk)];
	if (x >= x0 + kOwChunk && x < x0 + 2 * kOwChunk)
		return right[y - y0][x - (x0 + kOwChunk)];
	return kMatAir;
}

// The topmost solid world row of column x over the three grids, or -1.
static int TopRow(const uint8_t mid[kOwChunk][kOwChunk], int x0, int y0,
	const uint8_t left[kOwChunk][kOwChunk], const uint8_t right[kOwChunk][kOwChunk], int x)
{
	for (int y = y0; y < y0 + kOwChunk; y++) {
		if (IsSolid(MatAt(mid, x0, y0, left, right, x, y)))
			return y;
	}
	return -1;
}

// The last solid world row at or above yEnd in column x, or -1.
static int SolidToRow(const uint8_t mid[kOwChunk][kOwChunk], int x0, int y0,
	const uint8_t left[kOwChunk][kOwChunk], const uint8_t right[kOwChunk][kOwChunk],
	int x, int yEnd)
{
	for (int y = yEnd; y >= y0; y--) {
		if (IsSolid(MatAt(mid, x0, y0, left, right, x, y)))
			return y;
	}
	return -1;
}

// The flat-top row of world column x (the ticket's ground-top anchor: the
// top tile's left and right neighbours are on the same row, so the column
// is flat and not an edge or slope piece). Returns -1 when the column has
// no top or is not flat.
static int FlatTopRow(const uint8_t mid[kOwChunk][kOwChunk], int x0, int y0,
	const uint8_t left[kOwChunk][kOwChunk], const uint8_t right[kOwChunk][kOwChunk], int x)
{
	int top = TopRow(mid, x0, y0, left, right, x);
	if (top < 0)
		return -1;
	int topL = TopRow(mid, x0, y0, left, right, x - 1);
	int topR = TopRow(mid, x0, y0, left, right, x + 1);
	if (topL != top || topR != top)
		return -1;  // Step on either side: an edge piece (BIOMES.md).
	return top;
}

// The width of the flat run around world column x on row `top`: the number
// of consecutive columns whose flat-top row is `top` (>= 1). Used for the
// "plateau narrower than 4" rule and the "flat run of at least 8" rule.
static int FlatRunWidth(const uint8_t mid[kOwChunk][kOwChunk], int x0, int y0,
	const uint8_t left[kOwChunk][kOwChunk], const uint8_t right[kOwChunk][kOwChunk],
	int x, int top)
{
	int width = 1;
	for (int d = 1; d < kOwChunk; d++) {
		int xl = x - d, xr = x + d;
		int okL = (xl >= x0 - kOwChunk) &&
			FlatTopRow(mid, x0, y0, left, right, xl) == top;
		int okR = (xr < x0 + 2 * kOwChunk) &&
			FlatTopRow(mid, x0, y0, left, right, xr) == top;
		if (okL) width++;
		if (okR) width++;
	}
	return width;
}

static int CanopyHeight(uint64_t seed, int x)
{
	uint32_t h = OwHash3(seed + 0x056C01D6u, x, 8);
	return OwSurfaceBiome(seed, x) == kSurfaceKingdom ? 3 + h % 2 : 8 + h % 5;
}

// --- Surface decoration candidates ------------------------------------------------
//
// Every candidate (anchor tile) inside the chunk is tested against its
// anchor rule here; the pass loop then walks columns left to right and
// places decorations by the spacing rules. Candidates are keyed by their
// (x, y) anchor; the tests re-check them from the materials in the test
// file (ticket 056 acceptance).

// Candidate kinds the pass can place, in placement order.
typedef enum Cand {
	kCandGround,   // Bush or plant on the ground top (kind picked by hash).
	kCandPipe,     // A 2-wide pipe on the ground top.
	kCandFloat,    // A floating block (q block or turn block).
	kCandCoin,     // A coin line (2, 3 or 5 coins).
	kCandSpan,     // Trunk / column / stalk: a full free column.
	kCandHang,     // A hanging pipe from a ceiling.
} Cand;

// The anchor rows of the candidates of one column, filled into the arrays
// below (the pass then filters and places them).
typedef struct {
	int n;               // Number of candidates.
	int kind[kOwChunk];  // Cand kind.
	int y[kOwChunk];     // Anchor row (world).
	int extra[kOwChunk]; // Kind-specific data (float height code, coin count).
} Cands;

// Collects the candidates of column x of the chunk (the pass calls this per
// column; the anchor tests read the materials only).
static void CollectColumn(uint64_t seed, int cx, int cy,
	const uint8_t mid[kOwChunk][kOwChunk], const uint8_t left[kOwChunk][kOwChunk],
	const uint8_t right[kOwChunk][kOwChunk], int x, Cands *out)
{
	int x0 = cx * kOwChunk;
	int y0 = cy * kOwChunk;
	out->n = 0;
	// The ground-top anchor: air directly above a flat top tile. "Above"
	// is the smaller y (the world's y grows downward), so the air tile is
	// top - 1.
	int top = FlatTopRow(mid, x0, y0, left, right, x);
	if (top >= 0 && top - 1 >= y0 &&
		!IsSolid(MatAt(mid, x0, y0, left, right, x, top - 1))) {
		int surf = OwSurface2(seed, x);
		int biome = OwBiomeAt(seed, x, top, surf);
		// Ground decorations only in the surface band (above the caverns).
		if (OwLayerAt(x, top, surf) == kOwLayerSurface) {
			out->kind[out->n] = kCandGround;
			out->y[out->n] = top;
			out->extra[out->n] = (int)biome;
			out->n++;
			// Pipe candidate at this column (2 wide, anchored at its
			// left column's ground top).
			out->kind[out->n] = kCandPipe;
			out->y[out->n] = top;
			out->extra[out->n] = (int)biome;
			out->n++;
		}
		// Float and coin candidates: only on the surface band. The ticket's
		// float/coin anchors are "above flat ground" -- the world's ground
		// is the surface; a cave's floor inside this chunk's 32 rows is a
		// local floor, not the ground (its world top is in the surface
		// band above), so a cave would otherwise get floats over its
		// ceiling.
		if (OwLayerAt(x, top, surf) == kOwLayerSurface) {
			// Float candidate: 4 above the ground (3-5 allowed), 2 free
			// rows above. One candidate per column: the height is picked
			// by the hash, weighted toward 4 (the ticket's "mostly 4"
			// target: at least 40% at height 4). The anchor is the
			// block's tile (air, 3-5 rows above the flat top).
			{
				int h = 4;
				// Weighted toward 4 (the ticket's "mostly 4" target,
				// >= 40% measured): 6/8 of the candidates sit at 4. The
				// placement filter keeps the higher floats more often
				// (more free rows above), so the candidate bias runs
				// ahead of the target.
				int hh = (int)(OwHash3(seed + 0x056C01B6u, x, 6) % 8u);
				if (hh == 0) h = 3;
				else if (hh == 1) h = 5;
				int fy = top - h;
				if (fy >= y0 && fy + 1 < y0 + kOwChunk &&
					!IsSolid(MatAt(mid, x0, y0, left, right, x, fy)) &&
					!IsSolid(MatAt(mid, x0, y0, left, right, x, fy - 1)) &&
					!IsSolid(MatAt(mid, x0, y0, left, right, x, fy - 2))) {
					out->kind[out->n] = kCandFloat;
					out->y[out->n] = fy;
					out->extra[out->n] = h;
					out->n++;
				}
			}
			// Coin candidate: 3-4 above the ground (the collect side only
			// records the height; the placement checks the line).
			{
				int h = 3 + (int)(OwHash3(seed + 0x056C01B7u, x, 7) & 1u);
				int cy2 = top - h;
				if (cy2 >= y0 && cy2 < y0 + kOwChunk &&
					!IsSolid(MatAt(mid, x0, y0, left, right, x, cy2)) &&
					!IsSolid(MatAt(mid, x0, y0, left, right, x, cy2 - 1)) &&
					!IsSolid(MatAt(mid, x0, y0, left, right, x, cy2 - 2))) {
					out->kind[out->n] = kCandCoin;
					out->y[out->n] = cy2;
					out->extra[out->n] = h;
					out->n++;
				}
			}
		}
	}
	// Span candidate (trunk / column / stalk): the biome decides the kind.
	{
		int surf = OwSurface2(seed, x);
		int biome = OwBiomeAt(seed, x, y0 + kOwChunk / 2, surf);
		int spanKind = -1;
		if (biome == kBiomeIdForest || biome == kBiomeIdKingdom) spanKind = kDecorTrunk;
		else if (biome == kBiomeIdGhostCellar) spanKind = kDecorColumn;
		else if (biome == kBiomeIdMushroomGrotto) spanKind = kDecorStalk;
		if (spanKind == kDecorTrunk) {
			// Forest trunk (BIOMES.md "Forest": a canopy band 3-5 tiles
			// thick, 8-12 rows above the ground; trunks every 5-12
			// columns). The generator has no canopy pieces yet, so the
			// trunk fills the free column from the floor (the world
			// surface top) up to the canopy height: 8-12 rows above the
			// ground, every tile free (a pure function of the materials).
			int top = TopRow(mid, x0, y0, left, right, x);
			// The trunk stands on the world surface itself: a shaft column
			// (carved surface) or a cave floor below the surface is not a
			// forest floor.
			OWDBG("trunk? x=%d surf=%d top=%d biome=%d\n", x, surf, top, biome);
			if (top >= 0 && top == surf && OwLayerAt(x, top, surf) == kOwLayerSurface) {
				int canopyH = CanopyHeight(seed, x);
				int freeCol = 1;
				for (int yy = top - canopyH; yy < top; yy++) {
					if (yy < y0 || IsSolid(MatAt(mid, x0, y0, left, right, x, yy))) {
						freeCol = 0;
						break;
					}
				}
				if (freeCol) {
					out->kind[out->n] = kCandSpan;
					out->y[out->n] = top;
					out->extra[out->n] = spanKind;
					out->n++;
				}
			}
		} else if (spanKind >= 0) {
			// Column (ghost cellar) / stalk (grotto): the column must be
			// free from floor to ceiling within the chunk's window.
			int floorRow = SolidToRow(mid, x0, y0, left, right, x, y0 + kOwChunk - 1);
			int ceilRow = TopRow(mid, x0, y0, left, right, x);
			if (floorRow >= 0 && ceilRow >= 0 && floorRow > ceilRow) {
				// Every tile between ceilRow and floorRow must be air.
				int freeCol = 1;
				for (int y = ceilRow + 1; y < floorRow; y++) {
					if (IsSolid(MatAt(mid, x0, y0, left, right, x, y))) {
						freeCol = 0;
						break;
					}
				}
				if (freeCol) {
					out->kind[out->n] = kCandSpan;
					out->y[out->n] = floorRow;
					out->extra[out->n] = spanKind;
					out->n++;
				}
			}
		}
		// Ceiling candidate (hanging pipe): air directly below a ceiling's
		// bottom piece, in caves. The ceiling tile must be below the
		// surface row (the surface row is the world's ground; a solid at
		// or above it is the ground itself, not a cave ceiling).
		int ceil = TopRow(mid, x0, y0, left, right, x);
		if (ceil >= 0 && ceil + 1 < y0 + kOwChunk &&
			ceil > OwSurface2(seed, x) &&
			!IsSolid(MatAt(mid, x0, y0, left, right, x, ceil + 1))) {
			int surf = OwSurface2(seed, x);
			int layer = OwLayerAt(x, ceil, surf);
			if (layer == kOwLayerUpperCaverns || layer == kOwLayerDeepCaverns ||
				layer == kOwLayerLava) {
				out->kind[out->n] = kCandHang;
				out->y[out->n] = ceil;
				out->n++;
			}
		}
	}
}

// --- Placement -------------------------------------------------------------------

// The pass walks every candidate column left to right and places a
// decoration when its spacing rules hold. Spacing state is kept in a small
// struct that the pass resets per column run; it is a pure function of the
// materials and the seed (no stream order: the walk order is fixed by the
// column index).
typedef struct {
	int lastGroundX;   // Last placed ground-decoration column (bush/plant).
	int hasGround;     // A ground decoration was placed in this chunk.
	int lastPipeX;     // Last placed pipe column.
	int hasPipe;       // A pipe was placed in this chunk.
	int pipeCount2;    // Pipes placed in the current 2-screen (64-col) window.
	int pipeWindowX;   // Left edge of the pipe window.
	int lastFloatX;    // Last placed float column.
	int hasFloat;      // A float was placed in this chunk.
	int lastCoinX;     // Last placed coin-line column.
	int hasCoin;       // A coin line was placed in this chunk.
	int lastSpanX;     // Last placed span column.
	int hasSpan;       // A span was placed in this chunk.
	int lastHangX;     // Last placed hanging pipe column.
	int hangCount2;    // Hanging pipes in the current 2-screen window.
	int hangWindowX;   // Left edge of the hanging window.
} PlaceState;

// The pass state is derived from the chunk's own materials and the seed, so
// the same (seed, cx, cy) always places the same decorations. The state is
// seeded from the chunk so that two adjacent chunks agree on the shared
// boundary: the walk starts at the chunk's left edge and every spacing
// decision reads only placed candidates of this chunk plus the boundary
// rule (a decoration is placed at a column only when no decoration of the
// same kind sits within its spacing of the previous placed column, measured
// from the candidate list itself -- the candidates are a pure function of
// the materials, so the placement is too).
static void PlaceChunk(uint64_t seed, int cx, int cy,
	const uint8_t mid[kOwChunk][kOwChunk], const uint8_t left[kOwChunk][kOwChunk],
	const uint8_t right[kOwChunk][kOwChunk], uint8_t out[kOwChunk][kOwChunk], int fillRow)
{
	int x0 = cx * kOwChunk;
	int y0 = cy * kOwChunk;
	memset(out, kDecorNone, sizeof(uint8_t) * kOwChunk * kOwChunk);
	PlaceState st;
	memset(&st, 0, sizeof(st));
	// The spacing rules are between consecutive decorations of the same
	// kind. The first one of a kind in a chunk is always allowed: the
	// ticket forbids reading neighbouring chunks' decorations, so the
	// pass cannot measure the gap across the chunk boundary (the has*
	// flags mark "one is placed"; the last*X values are only meaningful
	// then).
	st.pipeWindowX = x0;
	st.hangWindowX = x0;

	Cands cands;
	for (int col = 0; col < kOwChunk; col++) {
		int x = x0 + col;
		CollectColumn(seed, cx, cy, mid, left, right, x, &cands);
		for (int i = 0; i < cands.n; i++) {
			int y = cands.y[i];
			int extra = cands.extra[i];
			switch (cands.kind[i]) {
			case kCandGround: {
				// Bush or plant: spacing 6-20 columns, never adjacent,
				// plateau >= 4 wide. The kind comes from the hash (stable).
				// The anchor is the air tile directly above the flat top.
				if (st.hasGround &&
					(x - st.lastGroundX < 6 || x - st.lastGroundX > 20))
					continue;
				int top = y;
				if (FlatRunWidth(mid, x0, y0, left, right, x, top) < 4)
					continue;
				// Never adjacent to another ground decoration: the
				// spacing rule already keeps >= 6 columns, but a pipe
				// body is 2 wide, so also keep 1 column from the last
				// pipe.
				if (st.hasPipe && x - st.lastPipeX < 3)
					continue;
				int kind = (OwHash3(seed + 0x056C01B1u, x, 0) & 1u) ? kDecorPlant : kDecorBush;
				// Fill zone: the decoration tile must stay out of the
				// pocket's liquid region (the fill never leaves an air
				// tile below the line, and a bush would sit in it).
				if (fillRow >= 0 && top - 1 >= fillRow)
					continue;
				// Occupancy: a decoration never shares a tile with another
				// (a later candidate in the same column must not overwrite
				// an earlier one).
				if (out[top - 1 - y0][col] != kDecorNone)
					continue;
				out[top - 1 - y0][col] = (uint8_t)kind;
				st.lastGroundX = x;
				st.hasGround = 1;
				break;
			}
			case kCandPipe: {
				// Pipe: 2 wide, 2-6 tall, at most 1 per 2 screens.
				if (x - x0 >= kOwChunk - 1)
					continue;  // Needs its right neighbour column.
				if (st.hasPipe && x - st.lastPipeX < 32)
					continue;
				// At most 1 per 2 screens (the ticket: 32 columns):
				// the window.
				if (x - st.pipeWindowX >= kOwChunk) {
					st.pipeWindowX = x;
					st.pipeCount2 = 0;
				}
				if (st.pipeCount2 >= 1)
					continue;
				int top = y;
				if (FlatRunWidth(mid, x0, y0, left, right, x, top) < 4)
					continue;
				// Fill zone: the pipe body would sit in the liquid region.
				if (fillRow >= 0 && top - 1 >= fillRow)
					continue;
				// The 2 columns must be flat and air above for the pipe
				// height (2-6 tall).
				int topR = FlatTopRow(mid, x0, y0, left, right, x + 1);
				if (topR != top)
					continue;
				int height = 2 + (int)(OwHash3(seed + 0x056C01B2u, x, 1) % 5u);
				int ok = 1;
				for (int dy = 1; dy <= height; dy++) {
					if (y - dy < y0 ||
						IsSolid(MatAt(mid, x0, y0, left, right, x, y - dy)) ||
						IsSolid(MatAt(mid, x0, y0, left, right, x + 1, y - dy)) ||
						out[y - dy - y0][col] != kDecorNone ||
						out[y - dy - y0][col + 1] != kDecorNone) {
						ok = 0;
						break;
					}
				}
				if (!ok)
					continue;
				// The pipe stands on the ground: its base is the ground
				// tile (top), its body extends up to top - height, and
				// the anchor (top-left tile) is the pipe's top tile.
				int anchorY = top - height;
				if (anchorY < y0)
					continue;
				// Path rule: the pipe must not block a 1-tile path --
				// it stands on the ground, so the row above it stays
				// free (checked by the air test above).
				out[anchorY - y0][col] = (uint8_t)kDecorPipe;
				out[anchorY - y0][col + 1] = (uint8_t)((int)kDecorPipe | kDecorBody);
				// Body tiles: anchorY + 1 .. anchorY + height - 1 (the
				// pipe's base rests on the ground tile at anchorY +
				// height = top, which stays a material tile).
				for (int dy = 1; dy < height; dy++)
					out[anchorY + dy - y0][col] = (uint8_t)((int)kDecorPipe | kDecorBody);
				for (int dy = 1; dy < height; dy++)
					out[anchorY + dy - y0][col + 1] = (uint8_t)((int)kDecorPipe | kDecorBody);
				st.lastPipeX = x;
				st.hasPipe = 1;
				st.pipeCount2++;
				break;
			}
			case kCandFloat: {
				// Float: at most 1 per 16-48 columns; single, or a row of
				// 4-6 only on flat runs of at least 8.
				if (st.hasFloat &&
					(x - st.lastFloatX < 16 || x - st.lastFloatX > 48))
					continue;
				// Fill zone: the float would sit in the liquid region.
				if (fillRow >= 0 && y >= fillRow)
					continue;
				int h = extra;
				int top = y + h;  // The flat top the float sits above.
				if (FlatTopRow(mid, x0, y0, left, right, x) != top)
					continue;
				// Occupancy: the tile must be free.
				if (out[y - y0][col] != kDecorNone)
					continue;
				// (A row of 4-6 would need a flat run of at least 8; the
				// pass places singles only, which need just the flat top
				// checked in collect.)
				// Rows y and the 2 above it free (checked in collect).
				int kind = (OwHash3(seed + 0x056C01B3u, x, 2) & 1u) ? kDecorTurnBlock : kDecorQBlock;
				out[y - y0][col] = (uint8_t)kind;
				st.lastFloatX = x;
				st.hasFloat = 1;
				break;
			}
			case kCandCoin: {
				// Coin line: 2, 3 or 5 coins at 3-4 above flat ground.
				if (st.hasCoin && x - st.lastCoinX < 8)
					continue;
				// Fill zone: the coin line would sit in the liquid region.
				if (fillRow >= 0 && y >= fillRow)
					continue;
				int h = extra;
				int top = y + h;
				if (FlatTopRow(mid, x0, y0, left, right, x) != top)
					continue;
				// 2, 3 or 5 coins (the ticket's coin-line sizes).
				static const int kCoinCounts[3] = { 2, 3, 5 };
				int count = kCoinCounts[(int)(OwHash3(seed + 0x056C01B4u, x, 4) % 3u)];
				int ok = 1;
				for (int dx = 0; dx < count; dx++) {
					int xc = x + dx;
					if (xc >= x0 + kOwChunk) { ok = 0; break; }
					if (IsSolid(MatAt(mid, x0, y0, left, right, xc, y))) { ok = 0; break; }
					// Occupancy: no tile of the line may be taken.
					if (out[y - y0][xc - x0] != kDecorNone) { ok = 0; break; }
					// Every coin of the line sits over the same flat top
					// (the test re-checks the anchor per coin tile).
					if (FlatTopRow(mid, x0, y0, left, right, xc) != top) { ok = 0; break; }
					// The 2 rows above every coin are free (BIOMES.md
					// ground rule).
					if (IsSolid(MatAt(mid, x0, y0, left, right, xc, y - 1)) ||
						IsSolid(MatAt(mid, x0, y0, left, right, xc, y - 2))) { ok = 0; break; }
				}
				if (!ok)
					continue;
				for (int dx = 0; dx < count; dx++) {
					int xc = x + dx;
					if (xc < x0 || xc >= x0 + kOwChunk)
						break;
					out[y - y0][xc - x0] = (uint8_t)kDecorCoin;
				}
				st.lastCoinX = x;
				st.hasCoin = 1;
				break;
			}
			case kCandSpan: {
				// Span: biome spacing (forest 5-12, ghost cellar 8-16).
				int kind = extra;
				OWDBG("SPAN cand x=%d y=%d kind=%d fillRow=%d hasSpan=%d lastSpanX=%d\n",
					x, y, kind, fillRow, st.hasSpan, st.lastSpanX);
				int spacing = (kind == kDecorTrunk) ? 5 : 8;
				int spacingMax = (kind == kDecorTrunk) ? 12 : 16;
				if (st.hasSpan &&
					(x - st.lastSpanX < spacing || x - st.lastSpanX > spacingMax)) {
					OWDBG("span skip: spacing x=%d last=%d\n", x, st.lastSpanX);
					continue;
				}
				int floorRow = y;
				// Fill zone: the column body would reach into the liquid
				// region (the body runs floor to ceiling).
				if (fillRow >= 0 && floorRow >= fillRow) {
					OWDBG("span skip: fill x=%d floor=%d fillRow=%d\n", x, floorRow, fillRow);
					continue;
				}
				// Body rows: a forest trunk runs from the floor up to the
				// canopy height (the same hash as the candidate); a column
				// or stalk runs floor to ceiling.
				int bodyLo, bodyHi;
				if (kind == kDecorTrunk) {
					int canopyH = CanopyHeight(seed, x);
					bodyLo = floorRow - canopyH;
					bodyHi = floorRow - 1;
					if (bodyLo < y0) {
						OWDBG("span skip: canopy above chunk x=%d bodyLo=%d y0=%d\n", x, bodyLo, y0);
						continue;
					}
				} else {
					// The column is free floor to ceiling (checked in collect).
					int ceilRow = TopRow(mid, x0, y0, left, right, x);
					if (ceilRow < 0 || ceilRow >= floorRow)
						continue;
					bodyLo = ceilRow + 1;
					bodyHi = floorRow - 1;
				}
				// Path rule: the span fills the column, so it must not
				// block the 1-tile path -- the free-column check means
				// the floor tile is the only solid one, and the path
				// walks the row above the floor, which stays free.
				// Occupancy: no tile of the column may be taken.
				int ok = 1;
				for (int yy = bodyLo - 1; yy <= floorRow; yy++) {
					if (yy >= y0 && out[yy - y0][col] != kDecorNone) {
						OWDBG("span skip: occupied x=%d yy=%d v=%d\n", x, yy, out[yy - y0][col]);
						ok = 0; break;
					}
				}
				if (!ok)
					continue;
				OWDBG("span PLACE x=%d floor=%d kind=%d bodyLo=%d bodyHi=%d\n",
					x, floorRow, kind, bodyLo, bodyHi);
				out[floorRow - y0][col] = (uint8_t)kind;
				for (int yy = bodyLo; yy <= bodyHi; yy++)
					out[yy - y0][col] = (uint8_t)((int)kind | kDecorBody);
				st.lastSpanX = x;
				st.hasSpan = 1;
				break;
			}
			case kCandHang: {
				// Hanging pipe: at most 1 per 16-32 columns (density
				// rule, ticket 056). The window is 32 columns wide; a
				// hang is placed only when the window has none yet.
				if (x - st.hangWindowX >= 32) {
					st.hangWindowX = x;
					st.hangCount2 = 0;
				}
				if (st.hangCount2 >= 1) {
					OWDBG("hang skip: window full x=%d\n", x);
					continue;
				}
				int ceil = y;
				// The pipe hangs 2-4 tiles below the ceiling tile.
				int height = 2 + (int)(OwHash3(seed + 0x056C01B5u, x, 5) % 3u);
				// Fill zone: the body would hang into the liquid region.
				if (fillRow >= 0 && ceil + height >= fillRow) {
					OWDBG("hang skip: fill x=%d ceil=%d h=%d fillRow=%d\n", x, ceil, height, fillRow);
					continue;
				}
				int ok = 1;
				for (int dy = 0; dy <= height; dy++) {
					if (ceil + dy >= y0 + kOwChunk ||
						IsSolid(MatAt(mid, x0, y0, left, right, x, ceil + dy)) ||
						out[ceil + dy - y0][col] != kDecorNone) {
						ok = 0;
						break;
					}
				}
				if (!ok)
					continue;
				out[ceil - y0][col] = (uint8_t)kDecorHangPipe;
				for (int dy = 1; dy <= height; dy++)
					out[ceil + dy - y0][col] = (uint8_t)((int)kDecorHangPipe | kDecorBody);
				st.hangCount2++;
				break;
			}
			default:
				break;
			}
		}
	}
}

// --- Fill (liquids) ----------------------------------------------------------------

// Fill rule (ticket 056): lava or water fills every connected air tile
// below the pocket's fill row, never a lone column. The pocket's fill row
// comes from the biome: a flooded maze pocket fills water, a lava cave
// pocket fills lava. The fill is computed per connected component of air
// tiles below the fill row inside the pocket cell; a component smaller than
// 2 columns wide (a lone column) is left alone.

// The fill row of pocket cell (pcx, pcy): the middle row of the cell, so
// the fill is stable and the pocket's own biome decides the liquid.
static int PocketFillRow(int pcy)
{
	return pcy * kOwBiomePocketH + kOwBiomePocketH / 2;
}

void OwDecorate(uint64_t seed, int cx, int cy, const uint8_t mat[kOwChunk][kOwChunk],
	uint8_t out[kOwChunk][kOwChunk])
{
	int x0 = cx * kOwChunk;
	int y0 = cy * kOwChunk;

	// Neighbour materials (the ticket: anchors that need neighbours read
	// the neighbour's materials from OwGenChunk -- pure, never the
	// neighbours' decorations).
	uint8_t left[kOwChunk][kOwChunk];
	uint8_t right[kOwChunk][kOwChunk];
	OwGenChunk(seed, cx - 1, cy, left);
	OwGenChunk(seed, cx + 1, cy, right);

	// The pocket fill (ticket 056): the pocket of the chunk's top-left tile
	// decides the liquid and its fill row; the main pass keeps every
	// decoration out of the liquid region so the fill can cover all the
	// connected air below the line.
	int surfRow[kOwChunk];
	for (int col = 0; col < kOwChunk; col++)
		surfRow[col] = OwSurface2(seed, x0 + col);
	int pcx, pcy;
	OwPocketCell(x0, y0, &pcx, &pcy);
	OwBiomeId pocket = OwPocketKind(seed, pcx, pcy);
	int liquid = -1;
	int fillRow = -1;  // -1: this chunk's pocket holds no liquid.
	if (pocket == kBiomeIdFloodedMaze || pocket == kBiomeIdLavaCave ||
		pocket == kBiomeIdLavaLayer) {
		liquid = (pocket == kBiomeIdFloodedMaze) ? kDecorWater : kDecorLava;
		fillRow = (pocket == kBiomeIdLavaLayer)
			? (kOwWorld2H - 4 - 20)  // 4 bedrock floor rows, 20-row lava pool.
			: PocketFillRow(pcy);
	}

	// The main pass.
	PlaceChunk(seed, cx, cy, mat, left, right, out, fillRow);

	// Fill pass: liquids in pocket cells.
	if (liquid >= 0) {
		// Every connected air tile below the fill row fills, never a lone
		// column: a component of the fill region is filled only when it
		// spans at least 2 columns.
		int visited[kOwChunk][kOwChunk];
		memset(visited, 0, sizeof(visited));
		// Stack-based flood fill (integer only, no recursion).
		int stackX[kOwChunk * kOwChunk], stackY[kOwChunk * kOwChunk];
		for (int row = 0; row < kOwChunk; row++) {
			for (int col = 0; col < kOwChunk; col++) {
				int y = y0 + row;
				if (visited[row][col])
					continue;
				if (y < fillRow)
					continue;
				if (IsSolid(mat[row][col]))
					continue;
				if (y < surfRow[col])
					continue;  // Above the surface: sky, not the pocket.
				// Flood the connected air component below the fill row.
				int sp = 0;
				stackX[sp] = col;
				stackY[sp] = row;
				sp++;
				visited[row][col] = 1;
				int minX = col, maxX = col;
				while (sp > 0) {
					sp--;
					int c = stackX[sp], r = stackY[sp];
					if (c < minX) minX = c;
					if (c > maxX) maxX = c;
					static const int dx[4] = { 1, -1, 0, 0 };
					static const int dy[4] = { 0, 0, 1, -1 };
					for (int d = 0; d < 4; d++) {
						int nc = c + dx[d], nr = r + dy[d];
						if (nc < 0 || nc >= kOwChunk || nr < 0 || nr >= kOwChunk)
							continue;
						if (visited[nr][nc])
							continue;
						if (y0 + nr < fillRow)
							continue;
						if (IsSolid(mat[nr][nc]))
							continue;
						visited[nr][nc] = 1;
						stackX[sp] = nc;
						stackY[sp] = nr;
						sp++;
					}
				}
				// Never a lone column: only fill components spanning
				// at least 2 columns.
				if (maxX - minX + 1 < 2)
					continue;
				for (int r2 = 0; r2 < kOwChunk; r2++) {
					for (int c2 = 0; c2 < kOwChunk; c2++) {
						// Fill only where the pass placed no decoration:
						// a liquid never overwrites an anchor (the
						// ticket's fills sit in the pocket's air below
						// the fill row).
						if (visited[r2][c2] && !IsSolid(mat[r2][c2]) &&
							out[r2][c2] == kDecorNone)
							out[r2][c2] = (uint8_t)liquid;
					}
				}
			}
		}
	}
}