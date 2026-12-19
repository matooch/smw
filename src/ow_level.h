#ifndef OW_LEVEL_H
#define OW_LEVEL_H

// Open-world level fill (ticket 005). Called from the game's level load while g_ow.active.
#include <stdint.h>
#include <stdbool.h>
#include "ow_store.h"

uint16_t OwTileToMap16(uint8_t t);  // Our OwTile id -> Map16 number (tileset-dependent numbers; no ROM data here).
uint8_t OwMap16ToTile(uint16_t m);  // Level table Map16 -> OwTile (anything not one of the three solids reads as air).
void OwLoadWindow(int x0);          // Sets g_ow.window_x0 = x0 and writes generation + stored edits into the level table.
void OwFillLevelTable(void);        // OwLoadWindow(g_ow.window_x0), at level load.
bool OwFlushWindow(void);           // Stores the table's differences from generation; false (nothing stored) if the store would overflow.
bool OwEditsSnapshot(OwWorldEdits *out);  // A copy of the store with the window flushed into it; g_ow is untouched. False if it would overflow.
bool OwEditRoom(void);              // False when the store is full: dig/place must be refused.
uint8_t OwTileAt(int wx, int y);     // The OwTile at world column wx, row y, from the table or the store.
void OwRebaseStep(void);            // Per frame: moves the window and every position when the players are near its edge.
void OwSpawnPlayer(void);           // Puts Mario near column 16, standing on the generated surface.

#endif
