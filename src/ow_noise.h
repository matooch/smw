#ifndef OW_NOISE_H
#define OW_NOISE_H

// Deterministic integer noise library (ticket 032). Pure; see ow_noise.c.
// Fixed point, 16 fractional bits. No floats, no rand, no libc math (WORKFLOW rule 7).
#include <stdint.h>

enum { kOwOne = 65536 };  // Fixed point one: noise output range is -kOwOne..kOwOne.

int32_t OwSmooth(int32_t t);                     // 0..kOwOne -> smoothstep 3t^2-2t^3, fixed point.
int32_t OwValue1(uint64_t seed, int32_t x, int32_t scale);            // 1D value noise, smooth between lattice points.
int32_t OwValue2(uint64_t seed, int32_t x, int32_t y, int32_t scale); // 2D value noise, bilinear with OwSmooth.
int32_t OwGrad2(uint64_t seed, int32_t x, int32_t y, int32_t scale);  // 2D gradient (Perlin-style) noise, 8 directions.
int32_t OwFractal2(uint64_t seed, int32_t x, int32_t y, int32_t scale, int octaves);  // fractal sum of OwGrad2.
int32_t OwFractal1(uint64_t seed, int32_t x, int32_t scale, int octaves);             // fractal sum of OwValue1.
int32_t OwWorley2(uint64_t seed, int32_t x, int32_t y, int32_t scale);  // distance in fixed-point tiles to the nearest feature point.

#endif
