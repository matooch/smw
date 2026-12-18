#include "ow_rng.h"

// SplitMix64 finaliser mix: avalanche, platform-independent integer ops only.
static uint64_t OwRngMix64(uint64_t z)
{
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
	return z ^ (z >> 31);
}

void OwRngSeed(OwRng *r, uint64_t seed)
{
	r->s = seed;
}

uint32_t OwRngNext(OwRng *r)
{
	r->s += 0x9E3779B97F4A7C15ULL;
	return (uint32_t)(OwRngMix64(r->s) >> 32);
}

uint32_t OwRngRange(OwRng *r, uint32_t n)
{
	return (uint32_t)(((uint64_t)OwRngNext(r) * n) >> 32);
}

uint32_t OwHash3(uint64_t seed, int32_t x, int32_t y)
{
	// Mix the seed first so a seed cannot slide into the x lane
	// (OwHash3(s,x,y) must differ from OwHash3(0,s^x,y)).
	uint64_t z = OwRngMix64(seed + 0x9E3779B97F4A7C15ULL);
	z = (z ^ (uint64_t)(uint32_t)x) * 0xC2B2AE3D27D4EB4FULL;
	z = (z ^ (uint64_t)(uint32_t)y) * 0x165667B19E3779F9ULL;
	return (uint32_t)(OwRngMix64(z) >> 32);
}
