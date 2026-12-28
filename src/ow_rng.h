#ifndef OW_RNG_H
#define OW_RNG_H

// Deterministic integer PRNG for the open world (WORKFLOW rule 7: integer-only, no libc random or clock reads).
// SplitMix64 stream plus a stateless coordinate hash; identical on every platform.
#include <stdint.h>

typedef struct OwRng { uint64_t s; } OwRng;

void     OwRngSeed(OwRng *r, uint64_t seed);
uint32_t OwRngNext(OwRng *r);              // SplitMix64, high 32 bits
uint32_t OwRngRange(OwRng *r, uint32_t n); // 0..n-1, (uint64)Next*n >> 32
uint32_t OwHash3(uint64_t seed, int32_t x, int32_t y); // stateless mix, no stream state

#endif
