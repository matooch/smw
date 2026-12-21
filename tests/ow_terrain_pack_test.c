#include "test.h"
#include "ow_terrain_pack.h"

// Runs from the repo root against the committed assets/ow_terrain.dat (no ROM, no smw-work).
int main(void) {
	CHECK(OwTerrainPackCount() == 35);
	{
		const uint8_t *m = OwTerrainMaskToFrame();
		int i, maxf = 0;
		CHECK(m != NULL);
		for (i = 0; m && i < 256; ++i) if (m[i] > maxf) maxf = m[i];
		CHECK(maxf == 46);
	}
	{
		const OwTerrainPackData *g = OwTerrainPack("grassland"), *b = OwTerrainPack("bedrock"), *gr = OwTerrainPack("grass");
		CHECK(g && g->used_tiles == 60 && g->registry_id == OW_TERRAIN_THEME);
		CHECK(b && b->used_tiles == 14 && b->registry_id == 15);
		CHECK(gr && gr->registry_id == 1);
		CHECK(OwTerrainPack("nope") == NULL);
	}
	{
		int p, i;
		for (p = 0; p < OwTerrainPackCount(); ++p) {
			const OwTerrainPackData *d = OwTerrainPackAt(p);
			for (i = 0; i < 7; ++i) CHECK(!(d->palette[i] & 0x8000));
			for (i = 0; i < OW_TERRAIN_FRAMES * 4; ++i) CHECK((d->frames[i] & 0x3FFF) < d->used_tiles);
		}
	}
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
