#ifndef OW_TERRAIN_RENDER_H
#define OW_TERRAIN_RENDER_H

// Spike 066, path B: an extended, render-only terrain layer. Pure functions of the world cells and world coordinates
// (no game state, no g_ram): 47-frame blob autotile from the terrain packs plus per-pixel material blending (a
// simplified integer port of smw-work/tools/terrain/blend.js). Cell ids are OwTile: 0 air, 1 grass, 2 dirt, 3 stone.
#include <stdint.h>

enum { kOwTerrainOutOfRange = 0xFF };  // A cell reader returns this outside the world: solid, same look as its neighbour.
typedef int (*OwTerrainCellFn)(int tx, int ty);

int OwTerrainRenderReady(void);  // Loads the grass/dirt/stone packs once; 0 if assets/ow_terrain.dat is missing.
// n (1..16) pixels of world row wy starting at world pixel wx, all inside one 16x16 cell. out[i] is 0 (transparent) or
// 0x8000 | BGR555. Returns 0 (out untouched) if the cell is air, else 1.
int OwTerrainRenderRun(OwTerrainCellFn cell, int wx, int wy, int n, uint16_t *out);

#endif
