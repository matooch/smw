#ifndef OW_POCKET_DRAW_H
#define OW_POCKET_DRAW_H

// Looks of the underground biomes (ticket 144): liquids, ledges, stalks and the backdrop, drawn in code. Render only:
// pure functions of the material cells, the world pixel and the clock; nothing here reaches the snapshot or the hash.
#include "ow_biome.h"
#include "ow_gen2.h"
#include "ow_terrain_render.h"

// Draw ids for the material cells. Never world tiles. kMatEnd + (biome - kBiomeIdLavaLayer) is a biome's own rock.
enum {
	kLookRockEnd = kMatEnd + kBiomeIdCount - kBiomeIdLavaLayer,
	kLookPlank = 250, kLookMushroomCap, kLookRootLedge,  // kMatLedge by biome.
	kLookPost = 246, kLookStem, kLookRoot                // kMatStalk by biome.
};

// The look of tile `id` in underground biome b (kBiomeIdCount = ordinary rock).
int OwPocketLook(OwBiomeId b, int id);
// Draws n pixels from world pixel (wx, wy), all in one tile. Returns 0 when the cell is not one of these looks.
// Clear pixels are 0, as in OwTerrainRenderRun.
int OwPocketDrawRun(OwTerrainCellFn cell, int wx, int wy, int n, uint32_t clock, uint16_t *out);
// The wall behind the air of biome b (0x8000 | BGR555).
uint16_t OwPocketBackdrop(OwBiomeId b, int x, int y);

// The wall of a cave in ordinary rock (ticket 225): the rock that was there, dim, in irregular lumps.
uint16_t OwRockBackdrop(int rock, int wx, int wy);
// Where to take the rock of a world pixel from, so that two rocks don't meet in a straight line.
void OwRockEdge(int wx, int wy, int *sx, int *sy);

#endif
