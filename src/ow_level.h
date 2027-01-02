#ifndef OW_LEVEL_H
#define OW_LEVEL_H

// Open-world level fill (ticket 005). Called from the game's level load while g_ow.active.
#include <stdint.h>
#include <stdbool.h>
#include "ow_store.h"

// Tileset 1 (the boot level) Map16 numbers (S6 note; no ROM data here). 0x100..0x10F are ledges (solid from above
// only), so the pieces collide through the hook in LmHook_ModifyMap16IDForSpecialBlocks (ticket 046).
enum {
  kMap16Blank = 0x25,   // The level's blank tile: air.
  kMap16Stone = 0x130,  // Solid gray cement: stays as it is.
  kMap16PieceFill = 0x03F,
  kMap16PieceTop = 0x100,
  kMap16PieceTopLeft = 0x145,
  kMap16PieceTopRight = 0x148,
  kMap16PieceInnerTopLeft = 0x14D,  // Candidates; verified by frame dump in 046.
  kMap16PieceInnerTopRight = 0x14F,
  kMap16PieceLeft = 0x14B,
  kMap16PieceRight = 0x14C,
  kMap16PieceBottom = 0x14E,
  kMap16PieceBottomLeft = kMap16PieceLeft,   // The set has no bottom corners; S6 uses the side walls.
  kMap16PieceBottomRight = kMap16PieceRight,
  kMap16PieceSingle = kMap16PieceTop,  // An isolated block looks like a top.
};

// Prototype: +1 descends to the right, -1 to the left. World tile coordinates.
bool OwSlopesWanted(void);    // The SMW_OW_SLOPES env var, cached; ticket 299 (the online handshake compares it).
bool OwSlopesEnabled(void);
int OwSlopeAt(int x, int y);

void OwLevelCheck(void);  // Map16 and back, for every tile.
uint16_t OwTileToMap16(uint8_t t);    // Our OwTile id -> default Map16 number (tileset-dependent; no ROM data here).
uint8_t OwMap16ToTile(uint16_t m);    // Level table Map16 -> OwTile (the ground pieces read as their kind; anything else not a solid reads as air).
uint16_t OwAutotileAt(int x, int y);   // The look Map16 of the ground tile at window (x, y) from the table's neighbours; stone and air pass through.
bool OwRetileAround(int x, int y);    // Writes OwAutotileAt into the level table for (x, y) and its 8 neighbours; false if one changed.
void OwLoadWindow(int x0);            // Sets g_ow.window_x0 = x0 and writes generation + stored edits into the level table.
void OwFillLevelTable(void);        // OwLoadWindow(g_ow.window_x0), at level load.
bool OwFlushWindow(void);           // Stores the table's differences from generation; false (nothing stored) if the store would overflow.
uint32_t OwWindowPending(OwPend *out);  // The window's edits not flushed yet (OwStoreDiff); g_ow is untouched. Room for kOwMaxPend.
uint8_t OwLightAt(int wx, int y);
int OwGhostLight(int x, int y);  // 0..256 at window pixel (x, y) from the ghost lamps and lanterns worn in this zone. For the picture only: no puzzle and no spawn asks.
bool OwTorchAt(int wx, int y);  // Same coordinates as OwTileAt.
uint8_t OwTileAt(int wx, int y);     // The OwTile at world column wx, window row y (world row y + window_y0), from the table or the world.
uint16_t OwBeyondMap16(int wx, int y); // Ticket 104 (render side): the look Map16 of the world tile outside the window, with a small cache; nothing is stored.
void OwRebaseStep(void);            // Per frame: moves the window and every position when the players are near its edge.
void OwSpawnPlayer(void);           // Puts Mario near column 16, standing on the generated surface.
enum { kOwSpawnRowFallback = 8 };    // Where Mario starts when the first 64 columns have no floor in the window.
// Ticket 057 prototype, SMW_OW_BIOMEGFX=1 (see ow_level.c): a second ground family drawn from VRAM tiles 0x200+.
bool OwBiomeGfx(void);                          // The env var is set and the open world is active.
uint16_t OwBiomeBase(uint16_t m);               // A family Map16 (0x200..0x2FF) -> the base piece number; others unchanged.
const uint16_t *OwBiomeMap16Words(uint16_t m);  // The 4 tile words of a family Map16 (a ring of 8 buffers).
void OwBiomeGfxUpload(void);                    // After UploadGraphicsFiles: the family's tiles into VRAM.
int OwBiomePalRow(void);

#endif
