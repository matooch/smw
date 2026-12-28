// World preview image tool (tickets 035, 054, 055, 056): draws the generated open
// world to a 24-bit BMP, one pixel per tile, so the generator can be judged
// by eye without playing. The world is unbounded across (054): full mode
// draws kPreviewCols columns starting at X0. Standalone: links only
// ow_gen2.c, ow_biome.c, ow_noise.c, ow_rng.c and ow_decor.c -- no game
// code, no ROM data.
//
// Usage:
//   ow_preview SEED OUT.bmp [scale] [x0]  full mode: kPreviewCols/scale x 512/scale px,
//                                         columns [x0, x0 + kPreviewCols) (x0 defaults to 0)
//   ow_preview SEED OUT.bmp crop X Y W H  2x-zoom crop: W x H tiles at (X, Y),
//                                          each tile drawn as a 2x2 pixel block
//   ow_preview SEED OUT.bmp biome [x0]    biome view (055): kPreviewCols/scale x
//                                          512/scale px of OwBiomeAt colours,
//                                          columns [x0, x0 + kPreviewCols)
//
// Full mode: the top 4 pixel rows are a band colored by OwBiomeAt. The
// world's top rows are always air (the surface is at row 100 or lower), so
// the band overwrites only sky and the image stays kPreviewCols x 512 at
// scale 1. Air gets two colors: sky blue above the surface, dark gray below
// it (cave air). Material counts are printed to stdout.
//
// Biome view (055): one pixel per tile coloured by the biome map
// (OwBiomeAt): the surface band takes the surface family colour, the
// cavern layers and pockets their own colours. The top 4 rows still carry
// the surface-family band.
//
// BMP layout follows src/frame_dump.c (ticket 013): 54-byte header,
// bottom-up BGR rows, padded to 4 bytes.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ow_gen2.h"
#include "ow_biome.h"
#include "ow_decor.h"

// One fixed color per material (24-bit RGB). The kMatAir slot is unused:
// air is drawn as sky or cave color depending on the surface row.
typedef struct {
	const char *name;
	uint8_t r, g, b;
} TColor;

static const TColor kSkyColor = { "air (sky)", 110, 190, 240 };
static const TColor kCaveColor = { "air (underground)", 45, 45, 50 };

static const TColor kMatColors[kMatCount] = {
	{ "air", 0, 0, 0 },             // kMatAir: replaced by kSky/kCaveColor.
	{ "grass", 74, 166, 66 },
	{ "dirt", 142, 96, 60 },
	{ "stone", 128, 128, 128 },
	{ "sand", 228, 208, 138 },
	{ "gravel", 150, 143, 133 },
	{ "clay", 172, 110, 88 },
	{ "mud", 96, 74, 54 },
	{ "snow", 240, 244, 248 },
	{ "ice", 158, 208, 238 },
	{ "copper", 204, 112, 52 },
	{ "iron", 176, 178, 188 },
	{ "silver", 218, 224, 230 },
	{ "gold", 248, 204, 44 },
	{ "gem", 198, 66, 216 },
	{ "bedrock", 24, 24, 26 },
	[kMatCoal] = { "coal", 72, 72, 89 },
};

// Surface family colours (biome band, full mode and biome view).
static const TColor kFamilyColors[kSurfaceFamilyCount] = {
	{ "plains", 96, 198, 96 },
	{ "forest", 34, 118, 54 },
	{ "sky", 120, 170, 230 },
	{ "night", 90, 70, 150 },
	{ "mushroom kingdom", 205, 85, 90 },
};

// Biome view colours (ticket 055): one per biome id.
static const TColor kBiomeViewColors[kBiomeIdCount] = {
	{ "plains", 96, 198, 96 },
	{ "forest", 34, 118, 54 },
	{ "sky", 120, 170, 230 },
	{ "night garden", 90, 70, 150 },
	{ "mushroom kingdom", 205, 85, 90 },
	{ "upper caverns", 110, 110, 120 },
	{ "deep caverns", 70, 70, 84 },
	{ "lava layer", 210, 80, 30 },
	{ "flooded maze", 60, 130, 200 },
	{ "lava cave", 240, 120, 40 },
	{ "ghost cellar", 180, 180, 210 },
	{ "castle ruins", 130, 100, 90 },
	{ "mushroom grotto", 220, 120, 180 },
	{ "root hollow", 110, 90, 60 },
};

// Decoration colours (ticket 056): one coloured dot per decoration kind,
// indexed by OwDecor. Drawn over the tile colour (decorations sit on air
// tiles; fills replace air, so their dots show against sky/cave colours).
static const TColor kDecorColors[] = {
	{ "none", 0, 0, 0 },                // kDecorNone: never drawn.
	{ "bush", 30, 110, 40 },
	{ "plant", 120, 220, 90 },
	{ "pipe", 0, 150, 0 },
	{ "q block", 250, 180, 40 },
	{ "turn block", 250, 120, 60 },
	{ "coin", 255, 230, 80 },
	{ "trunk", 110, 70, 40 },
	{ "column", 200, 200, 210 },
	{ "stalk", 230, 150, 200 },
	{ "hanging pipe", 60, 190, 170 },
	{ "lava", 240, 90, 20 },
	{ "water", 50, 110, 230 },
};
enum { kDecorColorCount = (int)(sizeof(kDecorColors) / sizeof(kDecorColors[0])) };

enum { kBandRows = 4, kPreviewCols = 4096 };  // Band height; columns drawn in full mode.

// Floor division by a positive divisor (mirrors ow_gen2.c; tools link no
// generator internals).
static int FloorDiv(int n, int d)
{
	int q = n / d;
	if ((n % d) && ((n < 0) != (d < 0)))
		q--;
	return q;
}

static void Put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xff);
	p[1] = (uint8_t)((v >> 8) & 0xff);
}

static void Put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xff);
	p[1] = (uint8_t)((v >> 8) & 0xff);
	p[2] = (uint8_t)((v >> 16) & 0xff);
	p[3] = (uint8_t)((v >> 24) & 0xff);
}

// Writes rgb (width x height, 24-bit RGB, top-down) as a 24-bit BMP.
// BMP rows run bottom-up, BGR, padded to 4 bytes (as src/frame_dump.c).
static bool WriteBmp(const char *path, const uint8_t *rgb, int width, int height)
{
	if (width < 1 || height < 1)
		return false;
	size_t rowBytes = (size_t)width * 3;
	size_t padded = (rowBytes + 3) & ~(size_t)3;
	uint8_t header[54];
	header[0] = 'B';
	header[1] = 'M';
	Put32(header + 2, (uint32_t)(54 + padded * (size_t)height));  // File size.
	Put32(header + 6, 0);                                         // Reserved.
	Put32(header + 10, 54);                                       // Pixel data offset.
	Put32(header + 14, 40);                                       // BITMAPINFOHEADER size.
	Put32(header + 18, (uint32_t)width);
	Put32(header + 22, (uint32_t)height);  // Positive: bottom-up rows.
	Put16(header + 26, 1);                 // Planes.
	Put16(header + 28, 24);                // Bits per pixel.
	Put32(header + 30, 0);                 // BI_rgb.
	Put32(header + 34, 0);                 // Image size: 0 for BI_rgb.
	Put32(header + 38, 0);
	Put32(header + 42, 0);
	Put32(header + 46, 0);
	Put32(header + 50, 0);
	uint8_t *row = malloc(padded);
	if (!row)
		return false;
	FILE *file = fopen(path, "wb");
	if (file) {
		bool ok = fwrite(header, 1, sizeof(header), file) == sizeof(header);
		for (int y = height - 1; ok && y >= 0; y--) {  // Bottom-up: the last source row first.
			const uint8_t *src = rgb + (size_t)y * rowBytes;
			for (int x = 0; x < width; x++) {
				row[x * 3 + 0] = src[x * 3 + 2];  // Blue.
				row[x * 3 + 1] = src[x * 3 + 1];  // Green.
				row[x * 3 + 2] = src[x * 3 + 0];  // Red.
			}
			memset(row + rowBytes, 0, padded - rowBytes);
			ok = fwrite(row, 1, padded, file) == padded;
		}
		if (fclose(file) != 0)
			ok = false;
		if (!ok)
			fprintf(stderr, "ow_preview: could not write %s\n", path);
	} else {
		fprintf(stderr, "ow_preview: could not open %s\n", path);
	}
	free(row);
	return file != NULL;
}

static void PutPixel(uint8_t *img, int width, int x, int y, const TColor *c)
{
	uint8_t *p = img + ((size_t)y * (size_t)width + (size_t)x) * 3;
	p[0] = c->r;
	p[1] = c->g;
	p[2] = c->b;
}

// Color of one tile: air splits into sky (above the surface) and cave
// (below it); everything else is its fixed material color.
static const TColor *TileColor(int mat, int y, int surf)
{
	// Ticket 144: the tiles of the underground biomes that are not items.
	static const TColor kWater = { "water", 50, 110, 230 }, kLava = { "lava", 250, 110, 20 };
	static const TColor kWood = { "stalk, ledge", 240, 205, 130 }, kLeaf = { "foliage", 60, 160, 60 };
	if (mat == kMatAir)
		return y < surf ? &kSkyColor : &kCaveColor;
	if (mat >= kMatCount)
		return mat == kMatWater ? &kWater : mat == kMatLava ? &kLava : OwFoliage(mat) ? &kLeaf : &kWood;
	return &kMatColors[mat];
}

static void PrintCounts(const char *what, uint64_t seed, const int64_t counts[kMatCount],
	int64_t airSky, int64_t airUnder, int64_t total)
{
	printf("%s seed %llu, %lld tiles\n", what, (unsigned long long)seed, (long long)total);
	printf("  %s: %lld\n", kSkyColor.name, (long long)airSky);
	printf("  %s: %lld\n", kCaveColor.name, (long long)airUnder);
	for (int m = 0; m < kMatCount; m++) {
		if (m == kMatAir || !OwNaturalMaterial(m))
			continue;
		printf("  %s: %lld\n", kMatColors[m].name, (long long)counts[m]);
	}
}

// Full mode: image (kPreviewCols/scale) x (512/scale), one pixel per scale x
// scale tile block (the block's top-left tile), biome band over the top 4
// rows. Draws columns [x0, x0 + kPreviewCols) of the unbounded world (054).
static int RunFull(uint64_t seed, const char *out, int scale, int x0)
{
	if (scale < 1) {
		fprintf(stderr, "ow_preview: scale must be >= 1\n");
		return 2;
	}
	if (x0 < kOwGen2MinCx * kOwChunk || x0 + kPreviewCols > (kOwGen2MaxCx + 1) * kOwChunk) {
		fprintf(stderr, "ow_preview: start column %d outside the generated range\n", x0);
		return 2;
	}
	int width = kPreviewCols / scale;
	int height = kOwWorld2H / scale;
	if (width < 1 || height < 1) {
		fprintf(stderr, "ow_preview: scale %d too large for the %d x %d preview\n",
			scale, kPreviewCols, kOwWorld2H);
		return 2;
	}
	uint8_t *img = malloc((size_t)width * (size_t)height * 3);
	if (!img) {
		fprintf(stderr, "ow_preview: out of memory\n");
		return 1;
	}
	static uint8_t ch[kOwChunk][kOwChunk];
	static uint8_t decor[kOwChunk][kOwChunk];
	int64_t counts[kMatCount];
	int64_t airSky = 0, airUnder = 0;
	memset(counts, 0, sizeof(counts));
	for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++) {
		for (int cx = FloorDiv(x0, kOwChunk);
			(int64_t)cx * kOwChunk < (int64_t)x0 + kPreviewCols;
			cx++) {
			OwGenChunk(seed, cx, cy, ch);
			OwDecorate(seed, cx, cy, ch, decor);
			if (cy > 4)  // The game takes only the surface decorations (ow_village.c).
				memset(decor, kDecorNone, sizeof(decor));
			int surf[kOwChunk];
			for (int col = 0; col < kOwChunk; col++)
				surf[col] = OwSurface2(seed, cx * kOwChunk + col);
			for (int row = 0; row < kOwChunk; row++) {
				int y = cy * kOwChunk + row;
				for (int col = 0; col < kOwChunk; col++) {
					int x = cx * kOwChunk + col;
					if (x < x0 || x >= x0 + kPreviewCols)
						continue;  // Chunk overhang of the [x0, x0+kPreviewCols) window.
					int mat = ch[row][col];
					if (mat == kMatAir) {
						if (y < surf[col])
							airSky++;
						else
							airUnder++;
					} else {
						if (mat < kMatCount) counts[mat]++;
					}
					// Draw only the top-left tile of each scale x scale block.
					if (scale > 1 && ((x - x0) % scale != 0 || y % scale != 0))
						continue;
					int ox = (x - x0) / scale, oy = y / scale;
					if (ox >= width || oy >= height)
						continue;  // Scale that does not divide the window: clip.
					const TColor *tc = TileColor(mat, y, surf[col]);
					// Decorations draw as coloured dots over the tile (056).
					int dv = decor[row][col];
					if (dv != kDecorNone && OwDecorKind(dv) != kDecorWater && OwDecorKind(dv) != kDecorLava) {
						int dk = OwDecorKind(dv);
						if (dk >= 0 && dk < kDecorColorCount)
							tc = &kDecorColors[dk];
					}
					PutPixel(img, width, ox, oy, tc);
				}
			}
		}
	}
	// Biome band: the top 4 pixel rows, colored by the sampled column's
	// surface family (055: the biome map's region family).
	for (int c = 0; c < width; c++) {
		const TColor *bc = &kFamilyColors[OwSurfaceBiome(seed, x0 + c * scale)];
		for (int r = 0; r < kBandRows && r < height; r++)
			PutPixel(img, width, c, r, bc);
	}
	int64_t total = airSky + airUnder;
	for (int m = 0; m < kMatCount; m++)
		total += counts[m];
	bool ok = WriteBmp(out, img, width, height);
	free(img);
	if (!ok)
		return 1;
	PrintCounts("world", seed, counts, airSky, airUnder, total);
	printf("wrote %s (%d x %d, columns %d..%d)\n", out, width, height, x0, x0 + kPreviewCols - 1);
	return 0;
}

// Crop mode: W x H tiles at (X, Y) drawn at 2x zoom (each tile a 2x2 pixel
// block). No biome band: it is a zoom of one area. X is any column of the
// unbounded world (054); only the generated range is enforced.
static int RunCrop(uint64_t seed, const char *out, int x0, int y0, int w, int h)
{
	if (x0 < kOwGen2MinCx * kOwChunk || x0 + w > (kOwGen2MaxCx + 1) * kOwChunk ||
		y0 < 0 || w < 1 || h < 1 || y0 + h > kOwWorld2H) {
		fprintf(stderr, "ow_preview: crop %d %d %d %d outside the generated range\n",
			x0, y0, w, h);
		return 2;
	}
	int width = w * 2, height = h * 2;
	uint8_t *img = malloc((size_t)width * (size_t)height * 3);
	if (!img) {
		fprintf(stderr, "ow_preview: out of memory\n");
		return 1;
	}
	static uint8_t ch[kOwChunk][kOwChunk];
	static uint8_t decor[kOwChunk][kOwChunk];
	int64_t counts[kMatCount];
	int64_t airSky = 0, airUnder = 0;
	memset(counts, 0, sizeof(counts));
	for (int cy = FloorDiv(y0, kOwChunk); cy <= FloorDiv(y0 + h - 1, kOwChunk); cy++) {
		for (int cx = FloorDiv(x0, kOwChunk); cx <= FloorDiv(x0 + w - 1, kOwChunk); cx++) {
			OwGenChunk(seed, cx, cy, ch);
			OwDecorate(seed, cx, cy, ch, decor);
			if (cy > 4)  // The game takes only the surface decorations (ow_village.c).
				memset(decor, kDecorNone, sizeof(decor));
			int surf[kOwChunk];
			for (int col = 0; col < kOwChunk; col++)
				surf[col] = OwSurface2(seed, cx * kOwChunk + col);
			for (int row = 0; row < kOwChunk; row++) {
				int y = cy * kOwChunk + row;
				if (y < y0 || y >= y0 + h)
					continue;
				for (int col = 0; col < kOwChunk; col++) {
					int x = cx * kOwChunk + col;
					if (x < x0 || x >= x0 + w)
						continue;
					int mat = ch[row][col];
					if (mat == kMatAir) {
						if (y < surf[col])
							airSky++;
						else
							airUnder++;
					} else {
						if (mat < kMatCount) counts[mat]++;
					}
					const TColor *c = TileColor(mat, y, surf[col]);
					// Decorations draw as coloured dots over the tile (056).
					int dv = decor[row][col];
					if (dv != kDecorNone && OwDecorKind(dv) != kDecorWater && OwDecorKind(dv) != kDecorLava) {
						int dk = OwDecorKind(dv);
						if (dk >= 0 && dk < kDecorColorCount)
							c = &kDecorColors[dk];
					}
					int px = (x - x0) * 2, py = (y - y0) * 2;
					PutPixel(img, width, px, py, c);
					PutPixel(img, width, px + 1, py, c);
					PutPixel(img, width, px, py + 1, c);
					PutPixel(img, width, px + 1, py + 1, c);
				}
			}
		}
	}
	int64_t total = airSky + airUnder;
	for (int m = 0; m < kMatCount; m++)
		total += counts[m];
	bool ok = WriteBmp(out, img, width, height);
	free(img);
	if (!ok)
		return 1;
	PrintCounts("crop", seed, counts, airSky, airUnder, total);
	printf("wrote %s (%d x %d)\n", out, width, height);
	return 0;
}

// Biome view (ticket 055): the same grid as full mode, but every pixel is
// coloured by OwBiomeAt(seed, x, y, surfaceRow) instead of the material:
// the surface band shows the surface family, the cavern layers and pockets
// their own colours. The top 4 rows keep the surface-family band.
static int RunBiome(uint64_t seed, const char *out, int scale, int x0)
{
	if (scale < 1) {
		fprintf(stderr, "ow_preview: scale must be >= 1\n");
		return 2;
	}
	if (x0 < kOwGen2MinCx * kOwChunk || x0 + kPreviewCols > (kOwGen2MaxCx + 1) * kOwChunk) {
		fprintf(stderr, "ow_preview: start column %d outside the generated range\n", x0);
		return 2;
	}
	int width = kPreviewCols / scale;
	int height = kOwWorld2H / scale;
	if (width < 1 || height < 1) {
		fprintf(stderr, "ow_preview: scale %d too large for the %d x %d preview\n",
			scale, kPreviewCols, kOwWorld2H);
		return 2;
	}
	uint8_t *img = malloc((size_t)width * (size_t)height * 3);
	if (!img) {
		fprintf(stderr, "ow_preview: out of memory\n");
		return 1;
	}
	int64_t counts[kBiomeIdCount];
	memset(counts, 0, sizeof(counts));
	for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++) {
		for (int cx = FloorDiv(x0, kOwChunk);
			(int64_t)cx * kOwChunk < (int64_t)x0 + kPreviewCols;
			cx++) {
			for (int row = 0; row < kOwChunk; row++) {
				int y = cy * kOwChunk + row;
				for (int col = 0; col < kOwChunk; col++) {
					int x = cx * kOwChunk + col;
					if (x < x0 || x >= x0 + kPreviewCols)
						continue;  // Chunk overhang of the window.
					if (scale > 1 && ((x - x0) % scale != 0 || y % scale != 0))
						continue;  // Draw only the top-left tile of each block.
					int ox = (x - x0) / scale, oy = y / scale;
					if (ox >= width || oy >= height)
						continue;
					int surf = OwSurface2(seed, x);
					int b = OwBiomeAt(seed, x, y, surf);
					if (b < 0 || b >= kBiomeIdCount)
						continue;
					counts[b]++;
					PutPixel(img, width, ox, oy, &kBiomeViewColors[b]);
				}
			}
		}
	}
	// Surface-family band over the top 4 rows (as full mode).
	for (int c = 0; c < width; c++) {
		const TColor *bc = &kFamilyColors[OwSurfaceBiome(seed, x0 + c * scale)];
		for (int r = 0; r < kBandRows && r < height; r++)
			PutPixel(img, width, c, r, bc);
	}
	printf("biome view seed %llu, columns %d..%d\n",
		(unsigned long long)seed, x0, x0 + kPreviewCols - 1);
	for (int b = 0; b < kBiomeIdCount; b++)
		printf("  %s: %lld\n", kBiomeViewColors[b].name, (long long)counts[b]);
	bool ok = WriteBmp(out, img, width, height);
	free(img);
	if (!ok)
		return 1;
	printf("wrote %s (%d x %d)\n", out, width, height);
	return 0;
}

static void Usage(const char *argv0)
{
	fprintf(stderr, "usage: %s SEED OUT.bmp [scale] [x0]\n", argv0);
	fprintf(stderr, "       %s SEED OUT.bmp crop X Y W H\n", argv0);
	fprintf(stderr, "       %s SEED OUT.bmp biome [scale] [x0]\n", argv0);
	fprintf(stderr, "x0: first world column of full/biome mode (default 0; 054)\n");
}

int main(int argc, char **argv)
{
	if (argc >= 4 && strcmp(argv[3], "crop") == 0) {
		if (argc != 8) {
			Usage(argv[0]);
			return 2;
		}
		char *end;
		uint64_t seed = strtoull(argv[1], &end, 10);
		if (*end != 0 || end == argv[1]) {
			Usage(argv[0]);
			return 2;
		}
		long vals[4];
		for (int i = 0; i < 4; i++) {
			vals[i] = strtol(argv[4 + i], &end, 10);
			if (*end != 0 || end == argv[4 + i]) {
				Usage(argv[0]);
				return 2;
			}
		}
		return RunCrop(seed, argv[2], (int)vals[0], (int)vals[1], (int)vals[2], (int)vals[3]);
	}
	if (argc >= 4 && strcmp(argv[3], "biome") == 0) {
		if (argc != 4 && argc != 5 && argc != 6) {
			Usage(argv[0]);
			return 2;
		}
		char *end;
		uint64_t seed = strtoull(argv[1], &end, 10);
		if (*end != 0 || end == argv[1]) {
			Usage(argv[0]);
			return 2;
		}
		int scale = 1;
		if (argc >= 5) {
			scale = (int)strtol(argv[4], &end, 10);
			if (*end != 0 || end == argv[4]) {
				Usage(argv[0]);
				return 2;
			}
		}
		int x0 = 0;
		if (argc == 6) {
			long v = strtol(argv[5], &end, 10);
			if (*end != 0 || end == argv[5]) {
				Usage(argv[0]);
				return 2;
			}
			x0 = (int)v;
		}
		return RunBiome(seed, argv[2], scale, x0);
	}
	if (argc != 3 && argc != 4 && argc != 5) {
		Usage(argv[0]);
		return 2;
	}
	char *end;
	uint64_t seed = strtoull(argv[1], &end, 10);
	if (*end != 0 || end == argv[1]) {
		Usage(argv[0]);
		return 2;
	}
	int scale = 1;
	if (argc >= 4) {
		scale = (int)strtol(argv[3], &end, 10);
		if (*end != 0 || end == argv[3]) {
			Usage(argv[0]);
			return 2;
		}
	}
	int x0 = 0;
	if (argc == 5) {
		long v = strtol(argv[4], &end, 10);
		if (*end != 0 || end == argv[4]) {
			Usage(argv[0]);
			return 2;
		}
		x0 = (int)v;
	}
	return RunFull(seed, argv[2], scale, x0);
}