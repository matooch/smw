#ifndef OW_LEVEL_H
#define OW_LEVEL_H

// Open-world level fill (ticket 005). Called from the game's level load while g_ow.active.
#include <stdint.h>

uint16_t OwTileToMap16(uint8_t t);  // Our OwTile id -> Map16 number (tileset-dependent numbers; no ROM data here).
void OwFillLevelTable(void);        // Replaces the level's Layer 1 tiles with OwGenWindow(g_ow.seed).
void OwSpawnPlayer(void);           // Puts Mario near column 16, standing on the generated surface.

#endif
