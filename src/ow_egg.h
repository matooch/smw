#ifndef OW_EGG_H
#define OW_EGG_H

// The first Yoshi egg (ticket 171a): every world has a chest with one in a cave within 600 columns of the start. Pure,
// unit-tested in tests/ow_egg_test.c.
#include <stdint.h>
#include <stdbool.h>

enum { kEggNear = 600 };
bool OwEggChest(uint64_t seed, int *x, int *y);  // World tile of the chest.

#endif
