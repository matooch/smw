#ifndef OW_LOOT_H
#define OW_LOOT_H

// Ticket 277: what an enemy of the land may leave besides its own drop. Pure, tested in tests/ow_loot_test.c.
#include <stdint.h>

typedef struct OwLoot { uint8_t item, count, coins; } OwLoot;  // All zero: nothing more.
enum { kLootTough = 8 };  // Full HP of those that can leave a cape or a flower.

// h: one hash for each kill. row: world row it fell at, for the ore.
OwLoot OwLootRoll(uint32_t h, int hp, int row);

#endif
