#ifndef OW_FORT_DRAW_H
#define OW_FORT_DRAW_H

// Looks of the stronghold parts and fixtures (ticket 082), drawn in code. Render only.
#include <stdbool.h>
#include <stdint.h>

typedef struct OwFortLook { uint8_t art, row, state; } OwFortLook;  // art 0: nothing. row 1: the upper cell of a two-high part.

// True inside a stronghold or its apron, with the part at world cell (x, y) if there is one.
bool OwFortLookAt(int x, int y, OwFortLook *look);
// Pixel (u, v) of the 16 x 16 cell: 0x8000 | BGR555, or 0 to show the wall behind.
uint16_t OwFortPixel(OwFortLook look, int u, int v, uint32_t clock);

#endif
