#include "test.h"
#include "ow_world.h"

// FNV-1a 64-bit over the whole window buffer.
static uint64_t OwChecksumFNV1a(const uint8_t buf[kOwWindowH][kOwWindowW])
{
	uint64_t h = 0xCBF29CE484222325ULL;
	int y;
	int x;
	for (y = 0; y < kOwWindowH; ++y) {
		for (x = 0; x < kOwWindowW; ++x) {
			h ^= buf[y][x];
			h *= 0x100000001B3ULL;
		}
	}
	return h;
}

TEST_MAIN(
	// Golden: FNV-1a-64 of seed 1234's window (offset basis 0xCBF29CE484222325),
	// computed once with this exact generator; do not regenerate by hand.
	// (Changed from 0x2CC4BD89F44B7C84 by the review fix: 3 dirt rows instead of 2.)
	{
		uint8_t a[kOwWindowH][kOwWindowW];
		uint8_t b[kOwWindowH][kOwWindowW];
		uint64_t ca;
		uint64_t cb;
		OwGenWindow(1234, a);
		OwGenWindow(1234, b);
		ca = OwChecksumFNV1a(a);
		cb = OwChecksumFNV1a(b);
		CHECK(ca == 0xBFC32089F31252ACULL); // golden value, see note above
		CHECK(cb == ca);
	}
	// Seeds 1 and 2 differ.
	{
		uint8_t a[kOwWindowH][kOwWindowW];
		uint8_t b[kOwWindowH][kOwWindowW];
		int y;
		int x;
		int diff;
		OwGenWindow(1, a);
		OwGenWindow(2, b);
		diff = 0;
		for (y = 0; y < kOwWindowH; ++y) {
			for (x = 0; x < kOwWindowW; ++x) {
				diff |= (a[y][x] != b[y][x]);
			}
		}
		CHECK(diff);
	}
	// For 50 seeds: one grass per column, surface rows 12..20, |slope| <= 1,
	// rows 25..26 always stone, edge columns stone full height.
	{
		int s;
		for (s = 0; s < 50; ++s) {
			uint64_t sd = (uint64_t)(s + 1);
			uint8_t w[kOwWindowH][kOwWindowW];
			int x;
			int prev;
			OwGenWindow(sd, w);
			prev = -1;
			for (x = 0; x < kOwWindowW; ++x) {
				int y;
				int grasses;
				int surface;
				int d;
				// Edge columns are stone walls; surface checks apply to the interior.
				if (x < 2 || x >= kOwWindowW - 2) {
					continue;
				}
				grasses = 0;
				surface = -1;
				for (y = 0; y < kOwWindowH; ++y) {
					if (w[y][x] == (uint8_t)kOwGrass) {
						++grasses;
						surface = y;
					}
				}
				CHECK(grasses == 1);
				CHECK(surface >= 12 && surface <= 20);
				if (prev >= 0) {
					d = surface - prev;
					CHECK(d <= 1 && d >= -1);
				}
				prev = surface;
				// Under the grass: rows surface+1..surface+3 are dirt (unless
				// the floor starts first), and surface+4 is stone.
				{
					int k;
					for (k = 1; k <= 3; ++k) {
						int row = surface + k;
						if (row < 25) {
							CHECK(w[row][x] == (uint8_t)kOwDirt);
						}
					}
					if (surface + 4 < 25) {
						CHECK(w[surface + 4][x] == (uint8_t)kOwStone);
					}
				}
				// Floor rows are stone.
				CHECK(w[25][x] == (uint8_t)kOwStone);
				CHECK(w[26][x] == (uint8_t)kOwStone);
			}
			// Edge walls: stone full height.
			for (x = 0; x < 2; ++x) {
				int y;
				for (y = 0; y < kOwWindowH; ++y) {
					CHECK(w[y][x] == (uint8_t)kOwStone);
				}
			}
			for (x = kOwWindowW - 2; x < kOwWindowW; ++x) {
				int y;
				for (y = 0; y < kOwWindowH; ++y) {
					CHECK(w[y][x] == (uint8_t)kOwStone);
				}
			}
		}
	}
)
