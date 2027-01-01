#ifndef OW_FORT_DRAW_H
#define OW_FORT_DRAW_H

// Looks of the stronghold parts and fixtures (ticket 082), drawn in code. Render only.
#include <stdbool.h>
#include <stdint.h>

// lift_x, lift_y: from the cell's corner to the lift's, in pixels. outside: the sky shows behind it, no wall.
// art 0: nothing. row 1: the upper cell of a two-high part. water, raft: their tops in pixels below the top of the cell.
typedef struct OwFortLook { uint8_t art, row, state, number, crate, raft_x; int16_t water, raft, lift_x, lift_y; bool outside;
  uint8_t press; int16_t floor;  // A crusher at lift_x, lift_y: what it does (kFortCrush...) + 1, and where it lands.
  int16_t lava, mark, next; uint8_t heat;  // Tops of the lava, of its last row and of its next one, below the top of the cell. heat: 1 it runs, 2 it is
                                           // about to rise, 4 the column that starts it.
  uint8_t light; int16_t lamp_x, lamp_y;
  int16_t hall_height;  // Pixels above the floor at the top of a cell in Big Boo's hall, zero elsewhere.
  bool lot; int16_t lot_x, lot_y;  // A ghost house from outside: the cell of its sheet, or beside it. What shows behind the art is the house, or the sky.
  uint8_t open; } OwFortLook;  // The great gate, 7 x 8 cells, at lift_x, lift_y: open: how far its leaves have gone apart, floor: frames into its countdown,
                               // state: a bit for every lock that is lit. The travel pipe is there too, state: how deep it is still in the ground.
                               // light: 0 dark, 1 in the circle of the lamp at (lamp_x, lamp_y), the same way, 2 everywhere.

bool OwFortBadgeVisible(int x, int y);
// True inside a stronghold or its apron, with the part at world cell (x, y) if there is one.
bool OwFortLookAt(int x, int y, OwFortLook *look);
// A lit window of a ghost house's front: it shines at night.
bool OwFortLitWindow(int x, int y);
// World pixel (x, y) of the cell: 0x8000 | BGR555. Outside its shape a part shows the wall behind it.
uint16_t OwFortPixel(OwFortLook look, int x, int y, uint32_t clock);
// A bounce cap, 32 x 16: BGR555, or 0 outside its shape. dip: rows it is pressed down.
uint16_t OwCapPixel(int x, int y, bool awake, int dip);
// A Boo of a ring, 16 x 16, and whether it looks to the left.
uint16_t OwBooPixel(int x, int y, bool left);
// A cloud bridge of n tiles, n * 16 x 16, the same way.
uint16_t OwBridgePixel(int x, int y, int n);
// The wall behind the rooms, with the water in front of it.
uint16_t OwFortBackdrop(OwFortLook look, int x, int y, uint32_t clock);

#endif
