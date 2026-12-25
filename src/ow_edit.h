#ifndef OW_EDIT_H
#define OW_EDIT_H

// Open-world tile editing (ticket 008).
#include <stdint.h>
#include <stdbool.h>

bool OwStationFits(int slot, int x, int y);
bool OwPlaceSupported(int x, int y, uint8_t item);
int OwPipeSpot(int tx, int ty);  // The left column of a travel pipe with its foot at this cell, or -1: no room.
bool OwEditAllowed(int slot, int tx, int ty);
int OwMineFrames(uint8_t tile, uint8_t tool);
// Ticket 087d: what breaking window tile (tx, ty) breaks, a bit for each cell of the 3 x 3 from its upper left; bit 4 is the tile itself. With a wide
// glove on, a pick or shovel takes the blocks around it that it is made for and that take it `most` frames at most. *slowest: the longest of those.
int OwMineCells(int slot, int tx, int ty, int most, int *slowest);

// A stronghold's parts and zone journal replay only, inside the current window.
void OwSyncPuzzleTile(int x, int y, uint8_t tile);
void OwWriteCastleTile(int wx, int wy, uint8_t tile);  // World cell: castle stone, or water or air in place of one of the three.

// Ticket 145: the window tile player p's next action hits, under the pointer or in front. False when a pointer's tile is
// out of reach or behind other blocks. Reads any player's saved context, so the outline uses it too.
// Where place puts the held block: OwPlayerTarget, a bridge tile at an edge, or the near side of an aimed solid block.
bool OwPlaceTarget(int p, int *tx, int *ty);
bool OwPlayerTarget(int p, int *tx, int *ty);
// Ticket 190: whether the selected item puts a wall behind window tile (tx, ty), or takes the one there away.
bool OwWallFits(int p, int tx, int ty);
bool OwWallComesOff(int p, int tx, int ty);
uint8_t OwAimSide(int p);  // The pointer's side of the player: 1 left, 2 right, 0 without a pointer.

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

// Ticket 192. A door is a column of door tiles, and all of it moves.
void OwFlowFrame(void);  // Ticket 227: the water moves on, once a frame.
bool OwDoorToggle(int tx, int ty);  // False: no door there. One that someone stands in stays open.
void OwDoorBreak(int tx, int ty);
bool OwDoorUse(int player);  // The nearest door of the loaded player.

#endif
