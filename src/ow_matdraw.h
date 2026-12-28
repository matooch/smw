// Pure material render table (TILESET_PIPELINE layers 2 and 3). Integers only, no game headers.
// Ids: OwMat 0-15 (Air..Bedrock), 19 coal, 23 wood, 31 nova ore, and placed items 24 bench, 25 furnace, 26 brick, 27 glass.
#ifndef OW_MATDRAW_H
#define OW_MATDRAW_H
#include <stdint.h>

enum { OW_AUTO_NONE, OW_AUTO_BLOB47, OW_AUTO_FIXED };
enum { OW_BLEND_NONE, OW_BLEND_NATURAL, OW_BLEND_CONSTRUCTED };
#define OW_PACK_NONE 0xFF
#define OW_SKIN_NONE (-1)

typedef struct { uint8_t pack; uint8_t body; uint8_t autotile; uint8_t blend; int8_t priority; } OwMatDraw;

// Unknown ids return the Air entry (no pack, no autotile, no blend).
const OwMatDraw *OwMatDrawOf(int id);
// Registry folder name for a pack index, or NULL for OW_PACK_NONE/out of range.
const char *OwMatPackName(int pack);
// True only if both are natural materials with different bodies.
int OwMatBodiesBlend(int a, int b);
// Theme pack reskinning `body` in `biome`; OW_SKIN_NONE until QUESTIONS G13 is applied.
int OwBiomeSkin(int biome, int body);
#endif
