#include "test.h"
#include "ow_rng.h"

TEST_MAIN(
	// Golden values: first 4 OwRngNext outputs for seed 1, computed once with a
	// standalone SplitMix64 reference and pasted here. Do not regenerate by hand.
	{
		OwRng r;
		OwRngSeed(&r, 1);
		CHECK(OwRngNext(&r) == 2433363436u);
		CHECK(OwRngNext(&r) == 3203108257u);
		CHECK(OwRngNext(&r) == 4170425070u);
		CHECK(OwRngNext(&r) == 1908508304u);
	}
	// OwRngRange(r, 10) over 100,000 draws: every bucket in 9,000..11,000.
	{
		OwRng r;
		uint32_t counts[10] = { 0 };
		OwRngSeed(&r, 12345);
		int i;
		for (i = 0; i < 100000; ++i) {
			uint32_t v = OwRngRange(&r, 10);
			CHECK(v < 10);
			if (v < 10) ++counts[v];
		}
		for (i = 0; i < 10; ++i)
			CHECK(counts[i] >= 9000 && counts[i] <= 11000);
	}
	// OwHash3: distinct inputs differ, same inputs agree.
	{
		uint32_t a = OwHash3(1, 0, 0);
		uint32_t b = OwHash3(1, 1, 0);
		uint32_t c = OwHash3(2, 0, 0);
		CHECK(a != b);
		CHECK(b != c);
		CHECK(a != c);
		CHECK(OwHash3(1, 0, 0) == a);
		CHECK(OwHash3(1, 1, 0) == b);
		CHECK(OwHash3(2, 0, 0) == c);
		CHECK(OwHash3(1, 0, 0) != OwHash3(1, 0, 1));
		CHECK(OwHash3(1, 0, 0) != OwHash3(0, 1, 0));
		CHECK(OwHash3(5, 3, 7) != OwHash3(0, 6, 7));
	}
)
