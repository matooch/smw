#ifndef OW_ENDING_H
#define OW_ENDING_H
#include <stdint.h>

// The ending's five still pictures (ticket 089d, SCRIPT 9): lava glow, the cellar's lamps, the maze in sunlight, roots in leaf, the first
// village at dawn. Pure and drawn from scratch. x may lie outside 0-255 on a wide screen; y is 0-223.
uint32_t OwEndingPixel(int picture, int x, int y);
#endif
