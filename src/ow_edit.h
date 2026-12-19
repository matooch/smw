#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

// Writes map16 0x25 (air) or 0x100 (solid) at tile column x, row y: level table and VRAM, through GenerateTile.
// Returns false for any other map16 (not supported yet) or a position outside the window.
bool OwSetTile(int x, int y, uint16_t map16);
// Per frame, with that player's context loaded: X digs a solid aimed tile or places dirt on an air one (latched on the first held frame), repeating every 12 frames.
void OwPlayerEdit(int player);

#endif
