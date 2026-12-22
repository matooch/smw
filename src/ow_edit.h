#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

bool OwPlaceSupported(int x, int y, uint8_t item);
bool OwEditAllowed(int slot, int tx, int ty);
int OwMineFrames(uint8_t tile, uint8_t tool);

// A stronghold's parts and zone journal replay only, inside the current window.
void OwSyncPuzzleTile(int x, int y, uint8_t tile);
void OwWriteCastleTile(int wx, int wy, bool solid);  // World cell: castle stone, or air where there was some.

// Ticket 145: the window tile player p's next action hits, under the pointer or in front. False when a pointer's tile is
// out of reach or behind other blocks. Reads any player's saved context, so the outline uses it too.
// Where place puts the held block: OwPlayerTarget, a bridge tile at an edge, or the near side of an aimed solid block.
bool OwPlaceTarget(int p, int *tx, int *ty);
bool OwPlayerTarget(int p, int *tx, int *ty);
uint8_t OwAimSide(int p);  // The pointer's side of the player: 1 left, 2 right, 0 without a pointer.
void OwWriteCastleTile(int wx, int wy, bool solid);  // Castle stone or air at a world cell, from the primary zone.

// Replay the journal verbatim. Detached torches already have their own entries.
bool OwApplyTile(int x, int y, uint16_t map16);
// Edit the live table and detach unsupported torches when clearing a cell.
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
