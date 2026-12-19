#ifndef OW_WORLD_H
#define OW_WORLD_H

// Open-world terrain window and tile ids (ticket 003). Phase 1 window:
// 512 columns x 27 rows = 32 screens x 16 columns, the size of a horizontal
// level's tile table (blocks_map16_table_lo at g_ram+0xC800).
// Tile ids are our own; ticket 005 maps them to Map16.
#include <stdint.h>

enum { kOwWindowW = 512, kOwWindowH = 27, kOwWorldW = 2048 };  // World: 4 windows wide (ticket 020).

typedef enum OwTile {
	kOwAir = 0,
	kOwGrass,
	kOwDirt,
	kOwStone,
	kOwTileCount
} OwTile;

// Fills one window of tiles from a seed. Pure: same seed -> same bytes,
// on every machine (integer-only, no state outside out).
void  OwGenWindow(uint64_t seed, uint8_t out[kOwWindowH][kOwWindowW]);
// Columns x0..x0+w-1 (w <= kOwWindowW) of the kOwWorldW-wide world into out[][0..w-1]. Column x is the same in any window.
void  OwGenColumns(uint64_t seed, int x0, int w, uint8_t out[kOwWindowH][kOwWindowW]);
int   OwSurfaceRow(uint64_t seed, int x); // row of the grass tile in column x

#endif
