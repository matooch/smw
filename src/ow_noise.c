// Open-world noise library (ticket 032). Pure; see ow_noise.h.
#include "ow_noise.h"
#include "ow_rng.h"

// Floor division by a positive divisor: C truncates toward zero, we must floor so
// negative coordinates land in the right cell (no seam at 0).
static int32_t FloorDiv(int32_t n, int32_t d)
{
	int32_t q = n / d;
	if ((n % d) && ((n < 0) != (d < 0)))
		q--;
	return q;
}

// Lattice value in -kOwOne..kOwOne-1: hash mapped over the range.
static int32_t Lattice(uint64_t seed, int32_t x, int32_t y)
{
	uint32_t h = OwHash3(seed, x, y);
	return (int32_t)(((uint64_t)h * 2 * kOwOne) >> 32) - kOwOne;
}

// Unit direction from a hash: 8 directions, quantised so dot products stay exact.
// kOwOne/sqrt(2) = 46340.95..., rounded to 46341 so |g| = kOwOne for every direction
// (axis: 65536, diagonal: 46341*sqrt(2) ~ 65536).
static void GradDir(uint64_t seed, int32_t x, int32_t y, int32_t *gx, int32_t *gy)
{
	static const int32_t kSqrt2_16 = 46341;
	static const int32_t kDirs[8][2] = {
		{ kOwOne, 0 }, { kSqrt2_16, kSqrt2_16 }, { 0, kOwOne }, { -kSqrt2_16, kSqrt2_16 },
		{ -kOwOne, 0 }, { -kSqrt2_16, -kSqrt2_16 }, { 0, -kOwOne }, { kSqrt2_16, -kSqrt2_16 }
	};
	uint32_t d = OwHash3(seed, x, y) & 7u;
	*gx = kDirs[d][0];
	*gy = kDirs[d][1];
}

int32_t OwSmooth(int32_t t)
{
	if (t < 0)
		t = 0;
	if (t > kOwOne)
		t = kOwOne;
	// smoothstep 3t^2 - 2t^3 = t^2*(3-2t), in fixed point:
	// s = t * (t * (3*kOwOne - 2*t) >> 16) >> 16, which lands in 0..kOwOne.
	// 64-bit intermediates: t*(3*kOwOne-2t) <= 2^32, then t*that <= 2^32*2^16.
	int64_t tf = t;
	return (int32_t)((tf * ((tf * (3 * kOwOne - 2 * tf)) >> 16)) >> 16);  // 0..kOwOne
}

int32_t OwValue1(uint64_t seed, int32_t x, int32_t scale)
{
	if (scale < 1)
		scale = 1;
	int32_t cx = FloorDiv(x, scale);
	int32_t fx = x - cx * scale;  // 0..scale-1
	int32_t a = Lattice(seed, cx, 0);
	int32_t b = Lattice(seed, cx + 1, 0);
	int64_t t = (int64_t)fx * kOwOne / scale;  // 0..kOwOne
	// (b - a) * s can reach 2*kOwOne*kOwOne: 64-bit intermediates, no int32 overflow.
	int32_t s = OwSmooth((int32_t)t);
	return a + (int32_t)(((int64_t)(b - a) * s) >> 16);
}

int32_t OwValue2(uint64_t seed, int32_t x, int32_t y, int32_t scale)
{
	if (scale < 1)
		scale = 1;
	int32_t cx = FloorDiv(x, scale), cy = FloorDiv(y, scale);
	int64_t tx = (int64_t)(x - cx * scale) * kOwOne / scale;
	int64_t ty = (int64_t)(y - cy * scale) * kOwOne / scale;
	int32_t sx = OwSmooth((int32_t)tx);
	int32_t sy = OwSmooth((int32_t)ty);
	int32_t v00 = Lattice(seed, cx, cy);
	int32_t v10 = Lattice(seed, cx + 1, cy);
	int32_t v01 = Lattice(seed, cx, cy + 1);
	int32_t v11 = Lattice(seed, cx + 1, cy + 1);
	// (v - v) * s can reach 2*kOwOne*kOwOne: 64-bit intermediates, no int32 overflow.
	int64_t top = v00 + ((int64_t)(v10 - v00) * sx >> 16);
	int64_t bot = v01 + ((int64_t)(v11 - v01) * sx >> 16);
	return (int32_t)(top + ((bot - top) * (int64_t)sy >> 16));
}

int32_t OwGrad2(uint64_t seed, int32_t x, int32_t y, int32_t scale)
{
	if (scale < 1)
		scale = 1;
	int32_t cx = FloorDiv(x, scale), cy = FloorDiv(y, scale);
	// Offset inside the cell as a fraction 0..kOwOne, then the classic Perlin blend: each corner's
	// gradient dotted with the offset from that corner, mixed with smoothstep weights so the noise is
	// continuous across cell edges (0 at every lattice point).
	int64_t fx = (int64_t)(x - cx * scale) * kOwOne / scale, fy = (int64_t)(y - cy * scale) * kOwOne / scale;
	int64_t n[2][2];
	for (int j = 0; j <= 1; j++)
		for (int i = 0; i <= 1; i++) {
			int32_t gx, gy;
			GradDir(seed, cx + i, cy + j, &gx, &gy);
			n[j][i] = ((int64_t)gx * (fx - i * kOwOne) + (int64_t)gy * (fy - j * kOwOne)) >> 16;  // |n| <= sqrt(2)*kOwOne
		}
	int64_t sx = OwSmooth((int32_t)fx), sy = OwSmooth((int32_t)fy);
	int64_t top = n[0][0] + (((n[0][1] - n[0][0]) * sx) >> 16);
	int64_t bot = n[1][0] + (((n[1][1] - n[1][0]) * sx) >> 16);
	int64_t r = top + (((bot - top) * sy) >> 16);
	// 2D Perlin with unit gradients stays within about +-0.71; scale by sqrt(2) so it fills the range.
	r = r * 92682 >> 16;
	return (int32_t)(r > kOwOne ? kOwOne : r < -kOwOne ? -kOwOne : r);
}

// Amplitude-weighted average of `octaves` layers; each layer halves the scale
// (min 1) and the amplitude and uses its own seed. Result stays in -kOwOne..kOwOne.
static int32_t FractalSum(uint64_t seed, int32_t x, int32_t y, int32_t scale, int octaves,
	int32_t (*layer)(uint64_t, int32_t, int32_t, int32_t))
{
	if (scale < 1)
		scale = 1;
	if (octaves < 1)
		octaves = 1;
	int64_t sum = 0;
	int32_t amp = kOwOne, total = 0;
	for (int o = 0; o < octaves; o++) {
		int32_t s = scale >> o;  // Halves each layer; saturates at 0 for deep octaves.
		if (s < 1)
			s = 1;
		sum += (int64_t)amp * layer(seed + (uint64_t)o * 0x9E3779B97F4A7C15ULL, x, y, s);
		total += amp;
		amp >>= 1;
		if (amp < 1)
			break;  // Amplitude exhausted; stop, else the loop is unbounded.
	}
	// Rescale to -kOwOne..kOwOne (the weighted average is already inside; the clamp guards drift).
	int64_t out = sum * kOwOne / total;
	return (int32_t)(out > kOwOne ? kOwOne : out < -kOwOne ? -kOwOne : out);
}

static int32_t Grad2Layer(uint64_t seed, int32_t x, int32_t y, int32_t scale)
{
	return OwGrad2(seed, x, y, scale);
}

static int32_t Value1Layer(uint64_t seed, int32_t x, int32_t y, int32_t scale)
{
	(void)y;
	return OwValue1(seed, x, scale);
}

int32_t OwFractal2(uint64_t seed, int32_t x, int32_t y, int32_t scale, int octaves)
{
	return FractalSum(seed, x, y, scale, octaves, Grad2Layer);
}

int32_t OwFractal1(uint64_t seed, int32_t x, int32_t scale, int octaves)
{
	return FractalSum(seed, x, 0, scale, octaves, Value1Layer);
}

int32_t OwWorley2(uint64_t seed, int32_t x, int32_t y, int32_t scale)
{
	if (scale < 1)
		scale = 1;
	int32_t cx = FloorDiv(x, scale), cy = FloorDiv(y, scale);
	// The nearest feature point is always in the 3x3 cell block: jitter keeps a
	// point inside its own cell, so any point outside the block has a closer
	// candidate in the block.
	int64_t best = -1;
	for (int j = -1; j <= 1; j++)
		for (int i = -1; i <= 1; i++) {
			int32_t nx = cx + i, ny = cy + j;
			// Feature point jittered inside its cell.
			int64_t px = (int64_t)nx * scale + (int64_t)(OwHash3(seed, nx, ny * 3 + 1) % (uint32_t)scale);
			int64_t py = (int64_t)ny * scale + (int64_t)(OwHash3(seed, nx * 5 + 2, ny) % (uint32_t)scale);
			int64_t dx = (int64_t)x - px, dy = (int64_t)y - py;
			int64_t d2 = dx * dx + dy * dy;
			if (best < 0 || d2 < best)
				best = d2;
		}
	if (best == 0)
		return 0;
	// Integer square root of best * kOwOne^2 (distance in fixed point): seed the
	// Newton iteration at 2^ceil(log2/2) so it converges monotonically from above.
	int64_t n = best * (int64_t)kOwOne * kOwOne;  // sqrt(d2 * 2^32) = distance * kOwOne
	int64_t r = 1;
	while (r * r < n)
		r <<= 1;
	int64_t z = (r + n / r) >> 1;
	while (z < r) {
		r = z;
		z = (r + n / r) >> 1;
	}
	return (int32_t)r;
}