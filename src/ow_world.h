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

// Ticket 102: the game's world is generator v2 (src/ow_gen2.c): 512 rows deep, material ids = tile ids (OwMat 0-15).
// The game keeps the old width: world columns 0..kOwWorldW-1, with a stone wall in the two edge columns on each side
// (bedrock rows stay bedrock). Inside the walls OwGenTile is exactly OwGenChunk's output. Rows are world rows 0..511.
enum { kOwWorldRows = 512 };
// One generated tile (a chunk cache keyed by chunk, evicted first-in first-out, sits behind it: pure, same answer
// whatever the cache holds). Rows above the world are air, below it bedrock.
uint8_t OwGenTile(uint64_t seed, int x, int y);
// The window at world column x0, world row y0 (table row 0): out[row][col].
void    OwGenWindowAt(uint64_t seed, int x0, int y0, uint8_t out[kOwWindowH][kOwWindowW]);
// World row of table row 0 for a start at world column col: the generated surface lands on table row 16.
int     OwStartY0(uint64_t seed, int col);

#endif
