#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

// Writes the blank tile (map16 0x25) at tile column x, row y: level table and VRAM, through GenerateTile.
// Returns false for any other map16 (not supported yet) or a position outside the window.
bool OwSetTile(int x, int y, uint16_t map16);
// Per frame, with that player's context loaded: X digs the aimed tile, again every 12 frames while held.
void OwPlayerEdit(int player);

#endif
