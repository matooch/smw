#ifndef OW_FORT_DRAW_H
#define OW_FORT_DRAW_H

// Looks of the stronghold parts and fixtures (ticket 082), drawn in code. Render only.
#include <stdbool.h>
#include <stdint.h>

typedef struct OwFortLook { uint8_t art, row, state, number; } OwFortLook;  // art 0: nothing. row 1: the upper cell of a two-high part.

// True inside a stronghold or its apron, with the part at world cell (x, y) if there is one.
bool OwFortLookAt(int x, int y, OwFortLook *look);
// World pixel (x, y) of the cell: 0x8000 | BGR555. Outside its shape a part shows the wall behind it.
uint16_t OwFortPixel(OwFortLook look, int x, int y, uint32_t clock);
// A bounce cap, 32 x 16: BGR555, or 0 outside its shape. dip: rows it is pressed down.
uint16_t OwCapPixel(int x, int y, bool awake, int dip);
// The wall behind the rooms of stronghold `number`.
uint16_t OwFortBackdrop(int number, int x, int y, uint32_t clock);

#endif
