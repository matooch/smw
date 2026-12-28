#include "test.h"
#include "ow_blob.h"

// Typed-in copy of the generated terrain pack's table (original metadata, not ROM data).
static const uint8_t kRef[256] = {
	0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,
	0,1,2,16,4,5,6,17,8,9,10,18,12,13,14,19,
	0,1,2,3,4,5,20,21,8,9,10,11,12,13,22,23,
	0,1,2,16,4,5,20,24,8,9,10,18,12,13,22,25,
	0,1,2,3,4,5,6,7,8,9,10,11,26,27,28,29,
	0,1,2,16,4,5,6,17,8,9,10,18,26,27,28,30,
	0,1,2,3,4,5,20,21,8,9,10,11,26,27,31,32,
	0,1,2,16,4,5,20,24,8,9,10,18,26,27,31,33,
	0,1,2,3,4,5,6,7,8,34,10,35,12,36,14,37,
	0,1,2,16,4,5,6,17,8,34,10,38,12,36,14,39,
	0,1,2,3,4,5,20,21,8,34,10,35,12,36,22,40,
	0,1,2,16,4,5,20,24,8,34,10,38,12,36,22,41,
	0,1,2,3,4,5,6,7,8,34,10,35,26,42,28,43,
	0,1,2,16,4,5,6,17,8,34,10,38,26,42,28,44,
	0,1,2,3,4,5,20,21,8,34,10,35,26,42,31,45,
	0,1,2,16,4,5,20,24,8,34,10,38,26,42,31,46,
};

static uint8_t Canon(int m)
{
	int c = m & 15;
	if ((m & 16) && (m & 1) && (m & 2)) c |= 16;
	if ((m & 32) && (m & 2) && (m & 4)) c |= 32;
	if ((m & 64) && (m & 4) && (m & 8)) c |= 64;
	if ((m & 128) && (m & 8) && (m & 1)) c |= 128;
	return (uint8_t)c;
}

static uint32_t RefVariant(int32_t x, int32_t y)
{
	uint32_t h = (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u;
	h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15;
	return h % 3u;
}

static void Run(void)
{
	{
		int m, seen[256] = { 0 }, classes = 0;
		for (m = 0; m < 256; ++m) {
			CHECK(OwBlobFrame((uint8_t)m, 0, 0) % 47 == kRef[m]);
			CHECK(kRef[m] < 47);
			seen[Canon(m)] = 1;
		}
		for (m = 0; m < 256; ++m) classes += seen[m];
		CHECK(classes == 47);
		// Derived class index = rank of the canonical mask among the 47 canonical masks.
		for (m = 0; m < 256; ++m) {
			int rank = 0, c = Canon(m), k;
			for (k = 0; k < c; ++k) rank += seen[k];
			CHECK(rank == kRef[m]);
		}
	}
	{
		int32_t xs[] = { 0, 1, -1, 7, -13, 255, -1000, 999999, 1000000, 1000001, -999999, -1000000, -1000001 };
		int i, j, m;
		for (i = 0; i < 13; ++i)
			for (j = 0; j < 13; ++j)
				for (m = 0; m < 256; m += 51) {
					uint16_t f = OwBlobFrame((uint8_t)m, xs[i], xs[j]);
					CHECK(f == kRef[m] + 47u * RefVariant(xs[i], xs[j]));
					CHECK(f < 141);
				}
	}
	{
		int g;
		for (g = 0; g < 256; ++g) {
			CHECK(OwBlobMaskToGame(OwBlobMaskFromGame((uint8_t)g)) == g);
			CHECK(OwBlobMaskFromGame(OwBlobMaskToGame((uint8_t)g)) == g);
		}
		CHECK(OwBlobMaskFromGame(1) == 1);     // N
		CHECK(OwBlobMaskFromGame(2) == 16);    // NE
		CHECK(OwBlobMaskFromGame(4) == 2);     // E
		CHECK(OwBlobMaskFromGame(16) == 4);    // S
		CHECK(OwBlobMaskFromGame(64) == 8);    // W
		CHECK(OwBlobMaskFromGame(128) == 128); // NW
		CHECK(OwBlobMask(1, 0, 0, 0, 0, 0, 0, 0) == 1);
		CHECK(OwBlobMask(0, 1, 0, 0, 0, 0, 0, 0) == 2);
		CHECK(OwBlobMask(0, 0, 1, 0, 0, 0, 0, 0) == 4);
		CHECK(OwBlobMask(0, 0, 0, 1, 0, 0, 0, 0) == 8);
		CHECK(OwBlobMask(0, 0, 0, 0, 1, 1, 1, 1) == 0xF0);
	}
}

TEST_MAIN(Run())
