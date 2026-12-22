#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

bool OwEditAllowed(int slot, int tx, int ty);
int OwMineFrames(uint8_t tile, uint8_t tool);

// Puzzle transitions and zone journal replay only, inside the current window.
void OwSyncPuzzleTile(int x, int y, uint8_t tile);
bool OwPuzzleInteract(int player, uint8_t press);  // press: kOwActBreak, kOwActPlace.

// Ticket 145: the window tile player p's next action hits, under the pointer or in front. False when a pointer's tile is
// out of reach or behind other blocks. Reads any player's saved context, so the outline uses it too.
bool OwPlayerTarget(int p, int *tx, int *ty);
uint8_t OwAimSide(int p);  // The pointer's side of the player: 1 left, 2 right, 0 without a pointer.

// Writes map16 0x25 (air) or 0x100 (solid) at tile column x, row y: level table and VRAM, through GenerateTile.
// Returns false for any other map16 (not supported yet) or a position outside the window.
bool OwSetTile(int x, int y, uint16_t map16);
// Per frame, with that player's context loaded: break mines a solid target (ticket 037), place puts a block on an air
// one, repeating every 12 frames. Both go on while held.
void OwPlayerEdit(int player);

// Window pixels, half-open bounds. Empty outside the swing.
typedef struct OwToolRect { int x, y, w, h; } OwToolRect;
bool OwToolSwingActive(int player);
OwToolRect OwToolHitBox(int player);
// Ticket 037: cancel player's mine (a hit or a death does it; the player code calls this with the player loaded).
void OwMineCancel(int player);

#endif
