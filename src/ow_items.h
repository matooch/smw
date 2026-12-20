#ifndef OW_ITEMS_H
#define OW_ITEMS_H

// Open-world item and block registry (ticket 036). Pure: no game headers, unit-tested in
// tests/ow_items_test.c. One table (src/ow_items.c) describes every item id (uint8_t,
// 0 = empty) - blocks, materials, power-ups and tools - so the scattered switches over
// ids (map16 numbers, icon colors, stack sizes, power-up numbers) read their facts from
// here and a new block or item is one table row.
#include <stdint.h>

typedef enum OwKind { kKindNone, kKindBlock, kKindMaterial, kKindPowerUp, kKindTool } OwKind;

typedef struct OwItemDef {
  const char *name;    // Upper case, <= 12 chars, drawn by the HUD font.
  uint8_t kind, max_stack, hardness;  // hardness: dig frames with bare hands (0 = cannot dig, e.g. bedrock).
  uint8_t power_up;    // SMW power-up 1/2/3 for kKindPowerUp.
  uint8_t tool_tier;   // picks: 1 copper .. 4 gold; ores/blocks: tier needed to dig (0 = any).
  uint16_t map16;      // game tile for blocks that have one today (0 = none yet).
  uint32_t body, edge;  // icon colors 0xAARRGGBB.
} OwItemDef;

enum { kOwItemIdMax = 51 };  // The highest id with a row; above it OwItem returns a kKindNone row.

const OwItemDef *OwItem(uint8_t id);  // Never NULL: unknown ids return a kKindNone row.

// Ticket 037: frames to dig `block` with the selected hotbar item `selected_item`, or -1 when it cannot be
// dug at all (hardness 0, or the block's tool_tier is above the selected tool's tier; bare hands are tier 0).
// Otherwise the hardness divided by (1 + pick tier), at least 2.
int OwDigFrames(uint8_t block, uint8_t selected_item);

#endif