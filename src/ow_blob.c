#include "ow_blob.h"

// Mirrors the generated terrain pack's terrain_frame(): original art metadata, not ROM data.
static const uint8_t kFrames[256] = {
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

uint8_t OwBlobMask(bool n, bool e, bool s, bool w, bool ne, bool se, bool sw, bool nw)
{
	return (uint8_t)(n | e << 1 | s << 2 | w << 3 | ne << 4 | se << 5 | sw << 6 | nw << 7);
}

// game bit -> pipeline bit, in game order N,NE,E,SE,S,SW,W,NW
static const uint8_t kFromGame[8] = { 1, 16, 2, 32, 4, 64, 8, 128 };

uint8_t OwBlobMaskFromGame(uint8_t g)
{
	uint8_t m = 0;
	for (int i = 0; i < 8; ++i)
		if (g >> i & 1) m |= kFromGame[i];
	return m;
}

uint8_t OwBlobMaskToGame(uint8_t m)
{
	uint8_t g = 0;
	for (int i = 0; i < 8; ++i)
		if (m & kFromGame[i]) g |= (uint8_t)(1 << i);
	return g;
}

uint16_t OwBlobFrame(uint8_t mask, int32_t x, int32_t y)
{
	uint32_t h = (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u;
	h ^= h >> 16;
	h *= 0x7feb352du;
	h ^= h >> 15;
	return (uint16_t)(kFrames[mask] + 47u * (h % 3u));
}
