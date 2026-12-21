// Ground families (ticket 058, spike S7): one biome look for the ground pieces. Family 0 is grassland at the stock
// Map16 numbers; family f >= 1 has its own Map16 page (0x200 + 0x100*(f-1) + low byte of the stock piece), its
// ground tiles moved to its own FG4 range, and its own palette row. Pure: no game state.
#ifndef OW_FAMILY_H
#define OW_FAMILY_H

#include <stdbool.h>
#include <stdint.h>

enum { kOwFamilyCount = 3 };

typedef struct OwFamilyDef {
  uint16_t page;       // Map16 page of the family's pieces (0 for grassland: the stock numbers).
  uint16_t tile_base;  // First FG4 tile of the family's core pieces (stock: 0x180).
  uint8_t row;         // Palette row of the ground colours.
} OwFamilyDef;

const OwFamilyDef *OwFamily(int f);  // NULL outside 0..kOwFamilyCount-1.
bool OwFamilyIsGround(uint16_t m16);  // A stock ground piece: 03F, 100, 145-14F.
uint16_t OwFamilyMap16(int f, uint16_t piece);  // The family's number for a stock ground piece; family 0 unchanged.
bool OwFamilyPiece(uint16_t m16, int *f, uint16_t *piece);  // Inverse; false if m16 is not a family ground piece.
// A family's 4 tile words from the stock piece's: tiles 0x180-0x19F move to the family's range and take its row.
void OwFamilyWords(int f, const uint16_t base[4], uint16_t out[4]);

#endif  // OW_FAMILY_H
