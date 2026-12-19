# 032 — Integer noise library

Phase: 3b · Depends on: — · Branch: ow/032-noise · Status: todo

## Goal
A pure, integer-only noise library that the world generator (034) builds on. Same inputs give the same output on every
platform and compiler.

## Context
- `src/ow_rng.h` has `OwHash3(seed, x, y)`: a stateless 32-bit hash of a coordinate. Build every noise on it.
- Rules (WORKFLOW rule 7): no floats, no `rand`, no `time`, no libc math. Fixed point only.
- Pure modules with a test are the house pattern: `src/ow_inv.c` + `tests/ow_inv_test.c`; the Makefile picks up every
  `tests/*_test.c` automatically (read how `test:` builds one: it may list the src files a test links).

## Files
- create: `src/ow_noise.c`, `src/ow_noise.h`, `tests/ow_noise_test.c`
- edit: `Makefile` only if a new test needs its source listed (CRLF file: keep CRLF)
- do not touch: everything else

## Spec
Values are fixed point with 16 fractional bits: `kOwOne = 65536`. Noise output range is `-kOwOne..kOwOne`.
Coordinates in are integers (tile units) plus a `scale` (the feature size in tiles, >= 1).
```c
enum { kOwOne = 65536 };
int32_t OwSmooth(int32_t t);                       // 0..kOwOne -> smoothstep 3t^2-2t^3, in fixed point
int32_t OwValue1(uint64_t seed, int32_t x, int32_t scale);              // 1D value noise, smooth between lattice points
int32_t OwValue2(uint64_t seed, int32_t x, int32_t y, int32_t scale);   // 2D value noise, bilinear with OwSmooth
int32_t OwGrad2(uint64_t seed, int32_t x, int32_t y, int32_t scale);    // 2D gradient (Perlin-style) noise, 8 directions
// Fractal sum: `octaves` layers of OwGrad2; each layer halves the scale (min 1) and the amplitude; result rescaled to -kOwOne..kOwOne.
int32_t OwFractal2(uint64_t seed, int32_t x, int32_t y, int32_t scale, int octaves);
int32_t OwFractal1(uint64_t seed, int32_t x, int32_t scale, int octaves);  // same with OwValue1
// Worley / cellular: distance (in tiles, fixed point) from (x,y) to the nearest feature point; one point per cell of size `scale`.
int32_t OwWorley2(uint64_t seed, int32_t x, int32_t y, int32_t scale);
```
- Negative coordinates must work (floor division, not C truncation).
- Different octaves use different seeds (e.g. seed + octave * a large odd constant).
- Use 64-bit intermediates where products can overflow.

## Acceptance
- [ ] No warnings, `make test` passes. `ow_noise_test` checks:
  - every function stays inside its range over a 512 x 512 grid for 3 seeds;
  - `OwValue2` at lattice points equals the hashed lattice value; neighbouring tiles differ by at most kOwOne/scale*2;
  - the same seed gives the same FNV-1a hash over a 256 x 256 grid of `OwFractal2` (print the hash, and assert it
    against the value you print, so later changes are caught);
  - different seeds give different grids;
  - negative coordinates: the values at x = -1 and x = 0 are close (no seam at 0);
  - `OwWorley2` is 0 at a feature point and grows away from it.
- [ ] Report: paste the test output.

## Out of scope
Using it in the generator (034), any game code.

## Review (Claude, 2026-12-20)
Qwen (310a608; first attempt cut off at the output token limit, the runner retry finished it). Verdict: **accept with fix** (dae2e84 on ow/032-noise). Value noise, fractal sums, floor division and the tests are good. Two bugs fixed: `OwGrad2` summed the four corner dot products without interpolating, so it jumped at every cell edge (not Perlin); it now blends them with smoothstep and fills the range. `OwWorley2` returned distance * 256 instead of distance * kOwOne. Added a continuity test; new golden hash 67935ad0. **034/035 were started from 310a608**, before the fix: merge ow/032-noise into that chain when reviewing 034, and expect its golden hashes to change.
