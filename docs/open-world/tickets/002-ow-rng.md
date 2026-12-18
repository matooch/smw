# 002 — Deterministic integer RNG

Phase: 1 · Depends on: 001 · Branch: ow/002-ow-rng · Status: todo

## Goal
`src/ow_rng.h/.c` gives a seeded PRNG and a position hash that produce identical numbers on every platform.

## Context
- All open-world simulation must be integer-only and never use `rand()`, `time()` or floats (WORKFLOW rule 7).
- Use SplitMix64 for the stream and a coordinate hash for "noise at (seed, x, y)" so generation needs no state.

## Files
- create: `src/ow_rng.h`, `src/ow_rng.c`, `tests/ow_rng_test.c`

## Steps
1. API:
   ```c
   typedef struct OwRng { uint64_t s; } OwRng;
   void OwRngSeed(OwRng *r, uint64_t seed);
   uint32_t OwRngNext(OwRng *r);                // SplitMix64, high 32 bits
   uint32_t OwRngRange(OwRng *r, uint32_t n);   // 0..n-1, no modulo bias needed: (uint64)Next*n >> 32
   uint32_t OwHash3(uint64_t seed, int32_t x, int32_t y);  // stateless, mixes all inputs with SplitMix finaliser
   ```
2. Only `<stdint.h>` included in the header.

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes.
- [ ] Test: seed 1 → the first 4 `OwRngNext` values equal hard-coded golden values (compute once, paste in, comment
  that they are golden).
- [ ] Test: `OwRngRange(r, 10)` over 100,000 draws hits every bucket 9,000–11,000 times.
- [ ] Test: `OwHash3(1,0,0) != OwHash3(1,1,0) != OwHash3(2,0,0)`, and same inputs → same output.
- [ ] `grep -nE 'float|double|rand\(|time\(' src/ow_rng.*` finds nothing.

## Out of scope
Noise functions, generation.
