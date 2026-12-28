// Ground family graphics (tickets 059/060). See ow_family_gfx.h.
#include "ow_family_gfx.h"
#include "ow_family.h"
#include "ow_level.h"
#include <string.h>
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "consts.h"
#include "funcs.h"
#include "variables.h"

// Per family: the stock FG4 GFX file whose first 32 tiles are its ground core, and the stock foreground palette whose
// first 6 colours are its ground row. Cave: tileset 3 (file 0x1A, palette 2); castle stone: tileset 1 (file 0x18,
// palette 3; owner's pick 2026-12-21: forest's file 0x1F has no ground core, it drew as cloud).
static const struct { uint8_t gfx, palette; } kSrc[kOwFamilyCount] = {{0, 0}, {0x1A, 2}, {0x18, 3}};

static uint16_t g_tiles[kOwFamilyGfxTiles * 16];
static uint16_t g_pal[kOwFamilyCount][6];
static bool g_built;

static void Build(void) {
  uint8_t save[0xC00];
  memcpy(save, g_ram + 0xad00, sizeof(save));  // GraphicsDecompress works in g_ram: put it back after.
  for (int f = 1; f < kOwFamilyCount; f++) {
    const uint8_t *p = GraphicsDecompress(kSrc[f].gfx);
    for (int t = 0; t < 32; t++) {
      // 3bpp tile (24 bytes) -> SNES 4bpp (16 words), the same expansion as UploadGraphicsFiles_UploadGFXFile.
      uint16_t *d = &g_tiles[(OwFamily(f)->tile_base - kOwFamilyGfxFirstTile + t) * 16];
      const uint8_t *s = p + t * 24;
      for (int r = 0; r < 8; r++) {
        d[r] = (uint16_t)(s[r * 2] | s[r * 2 + 1] << 8);
        d[8 + r] = s[16 + r];
      }
    }
    memcpy(g_pal[f], OwFgPalette(kSrc[f].palette), sizeof(g_pal[f]));
  }
  memcpy(g_ram + 0xad00, save, sizeof(save));
  g_built = true;
}

const uint16_t *OwFamilyGfxTiles(void) {
  if (!g_built)
    Build();
  return g_tiles;
}

const uint16_t *OwFamilyGfxPalette(int f) {
  if (f < 1 || f >= kOwFamilyCount)
    return NULL;
  OwFamilyGfxTiles();
  return g_pal[f];
}

void OwFamilyGfxApplyCgram(void) {
  if (!OwBiomeGfx())
    return;
  for (int f = 1; f < kOwFamilyCount; f++)
    memcpy(&g_ppu->cgram[OwFamily(f)->row * 16 + 2], OwFamilyGfxPalette(f), sizeof(g_pal[f]));
}
