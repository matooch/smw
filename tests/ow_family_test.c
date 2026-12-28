#include "test.h"
#include "ow_family.h"

// Row 2 tiles 0x180 (x-flipped) and 0x19F, a slope tile, and another tile (outside the macro: braces with commas).
static const uint16_t kBase[4] = {0x0980 | 0x4000, 0x099F, 0x09A0, 0x0425};

TEST_MAIN(
	// Round trip for every stock ground piece and family; family 0 keeps the stock numbers.
	{
		int n = 0;
		for (int p = 0; p < 0x200; p++) {
			if (!OwFamilyIsGround((uint16_t)p))
				continue;
			n++;
			CHECK(OwFamilyMap16(0, (uint16_t)p) == p);
			for (int f = 1; f < kOwFamilyCount; f++) {
				uint16_t m = OwFamilyMap16(f, (uint16_t)p);
				CHECK(m >= 0x200);  // Never a stock block number.
				int g = -1;
				uint16_t q = 0;
				CHECK(OwFamilyPiece(m, &g, &q));
				CHECK(g == f && q == p);
			}
		}
		CHECK(n == 13);  // 03F, 100, 145-14F.
	}
	// Non-ground numbers: unchanged by OwFamilyMap16, rejected by OwFamilyPiece.
	{
		int f;
		uint16_t q;
		CHECK(OwFamilyMap16(1, 0x130) == 0x130);
		CHECK(!OwFamilyPiece(0x130, &f, &q));
		CHECK(!OwFamilyPiece(0x13F, &f, &q));
		CHECK(!OwFamilyPiece(0x230, &f, &q));  // Page 2, but 0x130 is not a ground piece.
		CHECK(!OwFamilyPiece(0x445, &f, &q));  // No family 3.
		CHECK(OwFamily(kOwFamilyCount) == 0 && OwFamily(-1) == 0);
	}
	// Words: core tiles move to the family's range and row; flip bits kept; others pass through.
	{
		const uint16_t *base = kBase;
		uint16_t out[4];
		OwFamilyWords(1, base, out);
		CHECK(out[0] == (0x4000 | 3 << 10 | 0x1C0));
		CHECK(out[1] == (3 << 10 | 0x1DF));
		CHECK(out[2] == base[2] && out[3] == base[3]);
		OwFamilyWords(2, base, out);
		CHECK(out[1] == (1 << 10 | 0x1FF));
		OwFamilyWords(0, base, out);
		CHECK(out[0] == base[0] && out[1] == base[1]);
	}
)
