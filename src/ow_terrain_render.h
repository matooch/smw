#ifndef OW_TERRAIN_RENDER_H
#define OW_TERRAIN_RENDER_H

// Terrain path B: an extended, render-only terrain layer. Pure functions of the world cells and world coordinates
// (no game state, no g_ram): 47-frame blob autotile from the terrain packs plus per-pixel material blending (a
// simplified integer port of smw-work/tools/terrain/blend.js). Cell ids are generator v2 OwMat values.
#include <stdint.h>

enum { kOwTerrainOutOfRange = 0xFF };  // A cell reader returns this outside the world: solid, same look as its neighbour.
typedef int (*OwTerrainCellFn)(int tx, int ty);

int OwTerrainRenderReady(void);  // Loads the generator v2 material packs once; 0 if assets/ow_terrain.dat is missing.
// Optional fast path for a reader that stays stable until the next draw.
// Call before each draw, including replays. Returns whether caching is enabled.
int OwTerrainBeginDraw(OwTerrainCellFn cell);

// n (1..16) pixels of world row wy starting at world pixel wx, all inside one 16x16 cell. out[i] is 0 (transparent) or
// 0x8000 | BGR555. Returns 0 (out untouched) for air or unavailable art, else 1.
void OwTerrainSlopeRun(int id, int slope, int wx, int wy, int n, uint16_t *out);
int OwTerrainRenderRun(OwTerrainCellFn cell, int wx, int wy, int n, uint32_t clock, uint16_t *out);

// Ticket 190: the wall (an OwItemWall id) behind that run, wherever out[i] is still 0. rim: a bit for each side of the cell
// where the wall ends (left, right, up, down). The panes of a window stay 0.
void OwWallRender(int wall, int rim, int wx, int wy, int n, uint16_t *out);

#endif
