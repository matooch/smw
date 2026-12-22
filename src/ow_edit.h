#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

bool OwEditAllowed(int slot, int tx, int ty);
int OwMineFrames(uint8_t tile, uint8_t tool);

// Puzzle transitions and zone journal replay only, inside the current window.
void OwSyncPuzzleTile(int x, int y, uint8_t tile);
bool OwPuzzleInteract(int player, uint8_t press);

// Writes map16 0x25 (air) or 0x100 (solid) at tile column x, row y: level table and VRAM, through GenerateTile.
// Returns false for any other map16 (not supported yet) or a position outside the window.
bool OwSetTile(int x, int y, uint16_t map16);
// Per frame, with that player's context loaded: Y mines a solid aimed tile (ticket 037), X places a block on an
// air one (latched on the first held frame, repeating every 12 frames).
void OwPlayerEdit(int player);

// Window pixels, half-open bounds. Empty outside the swing.
typedef struct OwToolRect { int x, y, w, h; } OwToolRect;
bool OwToolSwingActive(int player);
OwToolRect OwToolHitBox(int player);
// Ticket 037: cancel player's mine (a hit or a death does it; the player code calls this with the player loaded).
void OwMineCancel(int player);

#endif
