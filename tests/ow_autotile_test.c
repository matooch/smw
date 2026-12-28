#include "test.h"
#include "ow_autotile.h"

// Mirrors which bits the firing rule of OwAutotile reads (ticket 044's rules in order).
static uint8_t RuleReads(uint8_t n) {
  if (!(n & kNbN))  // 1. Top edge / outer corner / single.
    return kNbN | kNbW | kNbE;
  if (!(n & kNbW))  // 2. Left side.
    return kNbW | kNbE;
  if (!(n & kNbE))  // 2. Right side.
    return kNbW | kNbE;
  if (!(n & kNbNW) || !(n & kNbNE))  // 3. Inner corner.
    return kNbN | kNbW | kNbE | kNbNW | kNbNE;
  if (!(n & kNbS))  // 4. Bottom edge.
    return kNbS | kNbW | kNbE | kNbSW | kNbSE;
  return 0;  // 5. Fill reads nothing more.
}

TEST_MAIN(
	// Hand-picked case for every piece.
	CHECK(OwAutotile(0) == kPieceSingle);
	CHECK(OwAutotile(kNbS) == kPieceSingle);  // S alone: still a lone tile (N, W, E missing).
	CHECK(OwAutotile(kNbS | kNbSW | kNbSE | kNbW | kNbE) == kPieceTop);
	CHECK(OwAutotile(kNbS | kNbSW | kNbSE | kNbW | kNbE | kNbNE) == kPieceTop);  // Unread NE does not matter.
	CHECK(OwAutotile(kNbS | kNbSE | kNbSW | kNbE) == kPieceTopLeft);
	CHECK(OwAutotile(kNbS | kNbW) == kPieceTopRight);
	CHECK(OwAutotile(kNbN | kNbS) == kPieceLeft);
	CHECK(OwAutotile(kNbN | kNbW) == kPieceRight);
	CHECK(OwAutotile(kNbN | kNbE | kNbS | kNbW | kNbSE | kNbSW) == kPieceInnerTopLeft);  // NW missing.
	CHECK(OwAutotile(255 & ~kNbNE) == kPieceInnerTopRight);  // NE missing.
	CHECK(OwAutotile(kNbN | kNbW | kNbE | kNbNW | kNbNE | kNbSW | kNbSE) == kPieceBottom);
	CHECK(OwAutotile(kNbN | kNbW | kNbE | kNbNW | kNbNE | kNbSE) == kPieceBottomLeft);  // SW missing.
	CHECK(OwAutotile(kNbN | kNbW | kNbE | kNbNW | kNbNE | kNbSW) == kPieceBottomRight);  // SE missing.
	CHECK(OwAutotile(255) == kPieceFill);

	// Rule order: rule 2 beats rule 3 (E missing with N and W present is a right side, not an inner corner).
	CHECK(OwAutotile(kNbN | kNbW | kNbNW) == kPieceRight);
	CHECK(OwAutotile(kNbN | kNbNE | kNbE) == kPieceLeft);  // W missing beats a present NE.
	// Rule 3 beats rule 4: a missing NW is an inner corner even with S missing.
	CHECK(OwAutotile(kNbN | kNbE | kNbW | kNbSE | kNbSW) == kPieceInnerTopLeft);

	// All 256 masks: a valid piece, and no dependence on bits the rule does not read.
	int seen[kPieceCount];
	for (int i = 0; i < kPieceCount; i++) seen[i] = 0;
	for (int m = 0; m < 256; m++) {
		int p = OwAutotile(m);
		CHECK(p >= 0 && p < kPieceCount);
		seen[p]++;
		uint8_t reads = RuleReads(m);
		for (int b = 0; b < 8; b++) {
			uint8_t bit = (uint8_t)(1 << b);
			if ((m & bit) || (reads & bit))  // Only unset bits the rule does not read.
				continue;
			CHECK(OwAutotile(m | bit) == p);
		}
	}
	// Every piece is reachable.
	for (int i = 0; i < kPieceCount; i++) CHECK(seen[i] > 0);
)