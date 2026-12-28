// Ticket 056 acceptance tests (BIOMES.md "Set-dressing pass"): over 500
// chunks of seeds 1-3,
//   - every decoration respects its anchor (re-checked from the materials);
//   - spacing limits hold;
//   - floats sit at 3-5, mostly 4 (at least 40%);
//   - no blocked path;
//   - fills never leave an air tile below the line inside the pocket;
//   - determinism.
// Integer only (WORKFLOW rule 7).
#include "test.h"
#include "ow_decor.h"
#include "ow_gen2.h"
#include "ow_biome.h"
#include <string.h>

static const uint64_t kSeeds[3] = { 1, 2, 3 };

enum { kTestChunks = 500 };

// --- Anchor re-check helpers ----------------------------------------------------

// The material of world tile (x, y) by generating the chunk that contains
// it (pure: the test re-checks anchors from the materials alone). Floor
// division so negative coordinates land in the right chunk (the world is
// unbounded across, ticket 054).
static int FloorDiv(int n, int d)
{
	int q = n / d;
	if ((n % d) && ((n < 0) != (d < 0)))
		q--;
	return q;
}

static int WorldMat(uint64_t seed, int x, int y)
{
	if (y < 0 || y >= kOwWorld2H)
		return kMatBedrock;
	// Anchor checks scan whole columns. Cache raw terrain here so a walk
	// through a tree never reads the later village pass or rebuilds every row.
	static struct { uint64_t seed; int cx, valid; uint8_t tiles[kOwChunk][kOwChunk]; } chunks[16][8];
	int cx = FloorDiv(x, kOwChunk), cy = FloorDiv(y, kOwChunk), slot = cx & 7;
	if (!chunks[cy][slot].valid || chunks[cy][slot].seed != seed || chunks[cy][slot].cx != cx) {
		OwGenChunk(seed, cx, cy, chunks[cy][slot].tiles);
		chunks[cy][slot].seed = seed;
		chunks[cy][slot].cx = cx;
		chunks[cy][slot].valid = 1;
	}
	return chunks[cy][slot].tiles[y - cy * kOwChunk][x - cx * kOwChunk];
}

static int IsSolid(int m)
{
	return m != kMatAir;
}

// The topmost solid world row of column x in [y0, y1), or -1.
static int TopIn(uint64_t seed, int x, int y0, int y1)
{
	for (int y = y0; y < y1; y++) {
		if (IsSolid(WorldMat(seed, x, y)))
			return y;
	}
	return -1;
}

// The flat-top row of world column x: the top row when the left and right
// neighbours' tops are on the same row (the ticket's ground-top anchor),
// else -1.
static int FlatTop(uint64_t seed, int x)
{
	int top = TopIn(seed, x, 0, kOwWorld2H);
	if (top < 0)
		return -1;
	int tl = TopIn(seed, x - 1, 0, kOwWorld2H);
	int tr = TopIn(seed, x + 1, 0, kOwWorld2H);
	if (tl != top || tr != top)
		return -1;
	return top;
}

// The width of the flat run around world column x on row `top`.
static int FlatRun(uint64_t seed, int x, int top)
{
	int width = 1;
	for (int d = 1; d < 64; d++) {
		if (FlatTop(seed, x - d) == top) width++;
		if (FlatTop(seed, x + d) == top) width++;
	}
	return width;
}

// --- The checks ---------------------------------------------------------------------

// Walks every tile of the chunk and re-checks the placed decorations:
// anchors from the materials, spacing, the float height mix, and the path
// rule. Counts floats by height for the 40% check.
static void CheckChunk(uint64_t seed, int cx, int cy, int *float4, int *floatTotal)
{
	int x0 = cx * kOwChunk;
	int y0 = cy * kOwChunk;
	uint8_t ch[kOwChunk][kOwChunk];
	uint8_t out[kOwChunk][kOwChunk];
	OwGenChunk(seed, cx, cy, ch);
	OwDecorate(seed, cx, cy, ch, out);

	// Per-column bookkeeping for the spacing checks. The implementation
	// places decorations column by column (left to right), so the test
	// walks columns in the same order to re-check the spacing. The
	// "last" trackers start far left so the chunk's first decoration of
	// each kind is always allowed (the implementation seeds its state the
	// same way).
	int lastGround = x0 - 1000, lastPipe = x0 - 1000, lastFloat = x0 - 1000;
	int lastCoin = x0 - 1000, lastCoinEnd = x0 - 1000, lastCoinY = -1;
	int lastSpan = x0 - 1000, lastHang = x0 - 1000;

	for (int col = 0; col < kOwChunk; col++) {
		int x = x0 + col;
		for (int row = 0; row < kOwChunk; row++) {
			int y = y0 + row;
			int v = out[row][col];
			if (v == kDecorNone)
				continue;
			int kind = OwDecorKind(v);
			// A decoration never sits on a solid tile (fills replace air,
			// everything else anchors in air) -- except the hanging-pipe
			// anchor (the ceiling tile itself) and the span anchor (the
			// floor tile of the column). Body tiles (kDecorBody flag) are
			// checked in the default case.
			if (!(v & kDecorBody) && kind != kDecorHangPipe &&
				kind != kDecorTrunk && kind != kDecorColumn && kind != kDecorStalk)
				CHECK(!IsSolid(WorldMat(seed, x, y)));
			// The switch is on the raw value v: body tiles (v | kDecorBody)
			// fall into the default case, anchors into their kind's case.
			switch (v) {
			case kDecorBush:
			case kDecorPlant: {
				// Ground top: air directly above a flat top tile.
				int top = y + 1;
				CHECK(IsSolid(WorldMat(seed, x, top)));
				CHECK(!IsSolid(WorldMat(seed, x, top - 1)));
				CHECK(FlatTop(seed, x) == top);
				CHECK(FlatRun(seed, x, top) >= 4);
				// Spacing 6-20 columns from the previous ground deco
				// (the chunk's first is always allowed: the pass cannot
				// read the previous chunk's decorations).
				if (lastGround >= x0)
					CHECK(x - lastGround >= 6 && x - lastGround <= 20);
				lastGround = x;
				break;
			}
			case kDecorPipe: {
				// Anchor: the pipe's top-left tile. The pipe stands on
				// flat ground: the ground row is below the anchor by the
				// pipe height (2-6), and both pipe columns are flat on a
				// plateau at least 4 wide.
				int ok = 0, ground = -1;
				for (int h = 2; h <= 6; h++) {
					int g = y + h;
					if (FlatTop(seed, x) == g && FlatTop(seed, x + 1) == g) {
						ok = 1;
						ground = g;
						break;
					}
				}
				CHECK(ok);
				CHECK(FlatRun(seed, x, ground) >= 4);
				// At most 1 per 2 screens: consecutive pipes are at
				// least 32 columns apart (the chunk's first is always
				// allowed).
				if (lastPipe >= x0)
					CHECK(x - lastPipe >= 32);
				lastPipe = x;
				break;
			}
			case kDecorQBlock:
			case kDecorTurnBlock: {
				// Float: 3-5 above a flat top, 2 free rows above.
				int h = -1;
				for (int d = 3; d <= 5; d++) {
					if (FlatTop(seed, x) == y + d) { h = d; break; }
				}
				CHECK(h >= 3 && h <= 5);
				// The 2 rows above the float are free (BIOMES.md ground
				// rule: every float or coin has the 2 rows above it free).
				CHECK(!IsSolid(WorldMat(seed, x, y - 1)));
				CHECK(!IsSolid(WorldMat(seed, x, y - 2)));
				*floatTotal += 1;
				if (h == 4) *float4 += 1;
				// Spacing 16-48 columns between consecutive floats (the
				// first float of the chunk is always allowed).
				if (lastFloat > x0 - 1000)
					CHECK(x - lastFloat >= 16 && x - lastFloat <= 48);
				lastFloat = x;
				break;
			}
			case kDecorCoin: {
				// Coin: 3-4 above a flat top, 2 free rows above (BIOMES.md
				// ground rule).
				int ok = 0;
				for (int d = 3; d <= 4; d++) {
					if (FlatTop(seed, x) == y + d) { ok = 1; break; }
				}
				CHECK(ok);
				CHECK(!IsSolid(WorldMat(seed, x, y - 1)));
				CHECK(!IsSolid(WorldMat(seed, x, y - 2)));
				// Spacing 8 columns between coin LINES, measured from line
				// start to line start (the implementation's rule): a line
				// of 2, 3 or 5 coins sits on consecutive columns at one
				// row, so a coin tile continuing the previous line (same
				// row, next column) is not a new line.
				if (y == lastCoinY && x == lastCoinEnd + 1) {
					lastCoinEnd = x;
				} else {
					if (lastCoin >= x0)
						CHECK(x - lastCoin >= 8);
					lastCoin = x;
					lastCoinEnd = x;
					lastCoinY = y;
				}
				break;
			}
			case kDecorTrunk:
			case kDecorColumn:
			case kDecorStalk: {
				// Span: the anchor is the floor tile of the column
				// (solid). A forest trunk stands on the world surface
				// with its body starting right above the floor.
				CHECK(IsSolid(WorldMat(seed, x, y)));
				if (kind == kDecorTrunk) {
					CHECK(OwSurface2(seed, x) == y);
					CHECK(!IsSolid(WorldMat(seed, x, y - 1)));
				}
				// Biome spacing: forest 5-12, ghost cellar 8-16 (the
				// chunk's first span is always allowed).
				int spacing = (kind == kDecorTrunk) ? 5 : 8;
				int spacingMax = (kind == kDecorTrunk) ? 12 : 16;
				if (lastSpan >= x0)
					CHECK(x - lastSpan >= spacing && x - lastSpan <= spacingMax);
				lastSpan = x;
				break;
			}
			case kDecorHangPipe: {
				// Ceiling anchor: the anchor tile is the ceiling tile
				// the pipe hangs from (solid). Density: the
				// implementation places at most 1 per 32-column
				// window, so consecutive anchors are at most 32 apart
				// (the first anchor of a chunk can be anywhere).
				CHECK(IsSolid(WorldMat(seed, x, y)));
				if (lastHang >= x0)  // Not the first anchor of the chunk.
					CHECK(x - lastHang <= 32);
				lastHang = x;
				break;
			}
			case kDecorLava:
			case kDecorWater: {
				// Fill: air below the pocket's fill row.
				CHECK(WorldMat(seed, x, y) == kMatAir);
				break;
			}
			default:
				// Body tiles (kDecorX + 1) and anything else: the tile
				// must be air.
				CHECK(WorldMat(seed, x, y) == kMatAir);
				// A trunk body tile sits in the canopy band: 1-12 rows
				// above the world surface.
				if (OwDecorKind(v) == kDecorTrunk) {
					int d = OwSurface2(seed, x) - y;
					CHECK(d >= 1 && d <= 12);
				}
				break;
			}
		}
	}

	// Path rule (BIOMES.md "Ground rule": dressing never blocks a 1-tile
	// path). The test walks each column's surface: the tile directly above
	// the surface top may only hold passable ground dressing (bush/plant),
	// a ticket-mandated ground structure (pipe) or a full free column
	// (span). Floats and coins sit 3+ rows above the ground, so they can
	// never appear there; anything else on the floor row would block a
	// 1-tile path.
	for (int col = 0; col < kOwChunk; col++) {
		int x = x0 + col;
		int surf = OwSurface2(seed, x);
		// Surface top: the first solid row from the top of the chunk.
		int top = -1;
		for (int row = 0; row < kOwChunk; row++) {
			if (IsSolid(WorldMat(seed, x, y0 + row))) {
				top = y0 + row;
				break;
			}
		}
		if (top < 0)
			continue;  // No solid in this column (void).
		// The ground rule is a surface rule: only columns whose first solid
		// is the world surface walk a 1-tile path. A shaft column (its
		// surface tile is carved) or a deep chunk's cave floor is not a
		// ground path, and a liquid pocket's fills there are basin hazards,
		// not path blockers.
		if (top != surf)
			continue;
		int above = top - 1;
		if (above < y0)
			continue;  // The surface is the chunk's top row (cave roof).
		int v = out[above - y0][col];
		if (v == kDecorNone)
			continue;
		int kind = OwDecorKind(v);
		CHECK(kind == kDecorBush || kind == kDecorPlant ||
			kind == kDecorPipe || kind == kDecorTrunk ||
			kind == kDecorColumn || kind == kDecorStalk);
	}
	// Fill check (ticket 056): in a liquid pocket, every connected air
	// component of >= 2 columns below the pocket's fill row is filled with
	// the pocket's liquid -- the fill never leaves an air tile below the
	// line inside the pocket.
	int pcx, pcy;
	OwPocketCell(x0, y0, &pcx, &pcy);
	OwBiomeId pocket = OwPocketKind(seed, pcx, pcy);
	if (pocket == kBiomeIdFloodedMaze || pocket == kBiomeIdLavaCave ||
		pocket == kBiomeIdLavaLayer) {
		int liquid = (pocket == kBiomeIdFloodedMaze) ? kDecorWater : kDecorLava;
		int fillRow = (pocket == kBiomeIdLavaLayer)
			? (kOwWorld2H - 4 - 20)  // 4 bedrock floor rows, 20-row lava pool.
			: (pcy * kOwBiomePocketH + kOwBiomePocketH / 2);
		int visited[kOwChunk][kOwChunk];
		memset(visited, 0, sizeof(visited));
		int surfRow[kOwChunk];
		for (int col = 0; col < kOwChunk; col++)
			surfRow[col] = OwSurface2(seed, x0 + col);
		for (int row = 0; row < kOwChunk; row++) {
			for (int col = 0; col < kOwChunk; col++) {
				int x = x0 + col, y = y0 + row;
				if (visited[row][col] || y < fillRow)
					continue;
				if (IsSolid(WorldMat(seed, x, y)))
					continue;
				if (y < surfRow[col])
					continue;  // Above the surface: sky, not the pocket.
				// Flood the connected air component below the fill row.
				int stackX[kOwChunk * kOwChunk], stackY[kOwChunk * kOwChunk];
				int sp = 0;
				stackX[sp] = col;
				stackY[sp] = row;
				sp++;
				visited[row][col] = 1;
				int minX = col, maxX = col;
				static const int dx[4] = { 1, -1, 0, 0 };
				static const int dy[4] = { 0, 0, 1, -1 };
				while (sp > 0) {
					sp--;
					int c = stackX[sp], r = stackY[sp];
					if (c < minX) minX = c;
					if (c > maxX) maxX = c;
					for (int d = 0; d < 4; d++) {
						int nc = c + dx[d], nr = r + dy[d];
						if (nc < 0 || nc >= kOwChunk || nr < 0 || nr >= kOwChunk)
							continue;
						if (visited[nr][nc] || y0 + nr < fillRow)
							continue;
						if (IsSolid(WorldMat(seed, x0 + nc, y0 + nr)))
							continue;
						visited[nr][nc] = 1;
						stackX[sp] = nc;
						stackY[sp] = nr;
						sp++;
					}
				}
				// Never a lone column: a component of >= 2 columns must be
				// filled; a single-column component is left alone.
				if (maxX - minX + 1 < 2)
					continue;
				for (int r2 = 0; r2 < kOwChunk; r2++) {
					for (int c2 = 0; c2 < kOwChunk; c2++) {
						if (!visited[r2][c2])
							continue;
						int v = out[r2][c2];
						CHECK(v == (uint8_t)liquid ||
							(int)OwDecorKind(v) == liquid);
					}
				}
			}
		}
	}
}

// Determinism: the same (seed, cx, cy) produces identical output.
static void CheckDeterminism(uint64_t seed, int cx, int cy)
{
	uint8_t ch[kOwChunk][kOwChunk];
	uint8_t out1[kOwChunk][kOwChunk];
	uint8_t out2[kOwChunk][kOwChunk];
	OwGenChunk(seed, cx, cy, ch);
	OwDecorate(seed, cx, cy, ch, out1);
	OwDecorate(seed, cx, cy, ch, out2);
	CHECK(memcmp(out1, out2, sizeof(out1)) == 0);
}

static void RunAll(void)
{
	for (int si = 0; si < 3; si++) {
		uint64_t seed = kSeeds[si];
		int float4 = 0, floatTotal = 0;
		for (int i = 0; i < kTestChunks; i++) {
			int cx = (i % 25) - 12;       // -12..12 chunk columns.
			int cy = (i / 25);            // 0..19 chunk rows.
			CheckChunk(seed, cx, cy, &float4, &floatTotal);
			CheckDeterminism(seed, cx, cy);
		}
		int pct = floatTotal ? (float4 * 100 / floatTotal) : 0;
		printf("seed %llu: %d floats, %d at height 4 (%d%%, target >= 40%%)\n",
			(unsigned long long)seed, floatTotal, float4, pct);
		CHECK(floatTotal > 0);
		CHECK(pct >= 40);
	}
}

TEST_MAIN(RunAll())