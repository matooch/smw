// Ground family graphics (tickets 059/060, spike S7): the tiles and palette rows of the non-grassland families, built in
// memory from the stock GFX files and foreground palettes the game already loaded from smw_assets.dat. Nothing is
// stored; nothing here touches simulation state (the decompress scratch in g_ram is saved and restored).
#ifndef OW_FAMILY_GFX_H
#define OW_FAMILY_GFX_H

#include <stdint.h>

enum {
  kOwFamilyGfxFirstTile = 0x1C0,  // FG4 tiles 0x1C0-0x1FF: the cave core and the third family's core (32 tiles each).
  kOwFamilyGfxTiles = 64,
};

// Built on first use, then cached. 16 VRAM words per tile (4bpp), for FG4 tiles from kOwFamilyGfxFirstTile.
const uint16_t *OwFamilyGfxTiles(void);
// Colours 2-7 of family f's ground row (f = 1, 2); NULL for other f. Colours 0 and 1 are shared by all rows.
const uint16_t *OwFamilyGfxPalette(int f);
// Writes the family rows into CGRAM (not the g_ram mirror). Call after anything that copies the mirror into CGRAM.
void OwFamilyGfxApplyCgram(void);

const uint16_t *OwFgPalette(int setting);  // smw_00.c: the 12 colours of foreground palette `setting`.

#endif  // OW_FAMILY_GFX_H
