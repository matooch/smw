#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

bool OwPlaceSupported(int x, int y, uint8_t item);
bool OwEditAllowed(int slot, int tx, int ty);
int OwMineFrames(uint8_t tile, uint8_t tool);

// Puzzle transitions and zone journal replay only, inside the current window.
void OwSyncPuzzleTile(int x, int y, uint8_t tile);
void OwPuzzleWrite(int wx, int wy, bool solid);  // Castle stone or air at a world cell, from the primary zone.
bool OwPuzzleInteract(int player, uint8_t press);

// Replay the journal verbatim. Detached torches already have their own entries.
bool OwApplyTile(int x, int y, uint16_t map16);
// Edit the live table and detach unsupported torches when clearing a cell.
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
