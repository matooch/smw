#ifndef OW_SCENE_DRAW_H
#define OW_SCENE_DRAW_H

// Looks of the surface scenery (ticket 164), drawn in code. Render only, like ow_pocket_draw.h.
#include "ow_scene.h"
#include "ow_terrain_render.h"

// The draw id of tile `id` at surface column x: id plus 256 * (style + 1) for scenery, else id unchanged.
int OwSceneLook(uint64_t seed, int x, int id);
// For wild plants, out already holds the pixels. Fill in the hill behind them.
// Draws n pixels from world pixel (wx, wy), all in one tile. Returns 0 when the cell is not scenery.
int OwSceneDrawRun(OwTerrainCellFn cell, int wx, int wy, int n, uint16_t *out, bool wild);

#endif
