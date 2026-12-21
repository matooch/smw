#ifndef OW_TERRAIN_PACK_H
#define OW_TERRAIN_PACK_H

// Original terrain art packs (ticket 068), read once from assets/ow_terrain.dat (layout: tools/ow_terrain_pack.py).
// Not wired into the game yet. Little-endian hosts only, like the rest of the port.
#include <stdint.h>

#define OW_TERRAIN_FRAMES 141
#define OW_TERRAIN_THEME 0xFFFF

typedef struct OwTerrainPackData {
  char name[25];                 // "grassland" (biome theme) or "grass" (material folder)
  uint16_t registry_id;          // OwMat/OwItem id, or OW_TERRAIN_THEME
  uint16_t used_tiles;           // tile count n
  const uint8_t *tiles;          // n * 24 bytes of SNES 3bpp, pack-local tiles 0..n-1
  const uint16_t *palette;       // 7 BGR555 colours for pixel indices 1-7
  const uint16_t *frames;        // OW_TERRAIN_FRAMES * 4 words (TL, BL, TR, BR): tile | h << 14 | v << 15
} OwTerrainPackData;

// All return NULL / 0 if the file is missing or invalid (one warning on stderr, once).
int OwTerrainPackCount(void);
const OwTerrainPackData *OwTerrainPackAt(int index);
const OwTerrainPackData *OwTerrainPack(const char *name);
const uint8_t *OwTerrainMaskToFrame(void);  // 256 entries, frame 0..46; add 47 * variant (0..2)

#endif
