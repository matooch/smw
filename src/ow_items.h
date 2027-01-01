#ifndef OW_ITEMS_H
#define OW_ITEMS_H

// Open-world item and block registry (ticket 036). Pure: no game headers, unit-tested in
// tests/ow_items_test.c. One table (src/ow_items.c) describes every item id (uint8_t,
// 0 = empty) - blocks, materials, power-ups and tools - so the scattered switches over
// ids (map16 numbers, icon colors, stack sizes, power-up numbers) read their facts from
// here and a new block or item is one table row.
#include <stdint.h>

typedef enum OwKind { kKindNone, kKindBlock, kKindMaterial, kKindPowerUp, kKindTool, kKindKey, kKindHelm, kKindVest, kKindAccessory } OwKind;

enum { kOwItemGlass = 27, kOwItemHammer, kOwItemBoomerang, kOwItemBomb, kOwItemCopperSword = 36, kOwItemCopperShovel = 40, kOwItemCopperAxe = 44 };
typedef enum OwToolKind { kToolNone, kToolDig, kToolMelee, kToolThrow, kToolBomb, kToolCap } OwToolKind;
typedef enum OwDigKind { kDigNone, kDigPick, kDigShovel, kDigAxe } OwDigKind;

typedef struct OwToolDef {
  uint8_t kind, dig_kind, reach, swing_frames, damage, knockback;
  uint8_t fast_groups;
} OwToolDef;

typedef struct OwItemDef {
  const char *name;    // Upper case, <= 12 chars, drawn by the HUD font.
  uint8_t kind, max_stack, hardness;  // hardness: dig frames with bare hands (0 = cannot dig, e.g. bedrock).
  uint8_t power_up;    // SMW power-up 1/2/3 for kKindPowerUp.
  uint8_t tool_tier;   // tools: 1 copper .. 5 nova; ores/blocks: tier needed to dig (0 = any).
  uint16_t map16;      // game tile for blocks that have one today (0 = none yet).
  uint32_t body, edge;  // icon colors 0xAARRGGBB.
  OwToolDef tool;
  uint8_t dig_groups;  // A bench accepts both axes and picks.
} OwItemDef;

enum { kOwStrongholdKey = 22, kOwItemKey1 = 64, kOwItemSlingshot = 88, kOwItemFrostBomb, kOwItemWisp = 94, kOwItemIceFlower = 126, kOwItemSwiftShoes = 127, kOwItemLantern = 128, kOwItemMinerCharm = 129, kOwItemReedMask, kOwItemFrostCharm, kOwItemHeavyBoots = 132, kOwItemBounceCap = 133, kOwItemTideCharm = 134, kOwItemCloudJar = 135, kOwItemGhostLamp = 136, kOwItemWideGlove = 137, kOwItemEmberCloak = 138, kOwItemLastLight = 139, kOwItemTrowel = 140, kOwItemWoodPick = 142, kOwItemPipe = 143, kOwItemStoneWall = 144, kOwItemWindow = 148, kOwItemBlueprint = 150, kOwItemLifeHeart = 151, kOwItemIdMax = 151 };  // The highest id with a row; above it OwItem returns a kKindNone row.

const OwItemDef *OwItem(uint8_t id);  // Never NULL: unknown ids return a kKindNone row.

// Ticket 190: goes behind what stands in a cell (OwWallAt). 54, the wood one, was once a tile, and old worlds still have those.
static inline int OwItemWall(uint8_t id) { return id == 54 || (id >= kOwItemStoneWall && id <= kOwItemWindow); }

enum { kCapFrames = 600 };  // A bounce cap's life: 10 seconds.
enum { kJarFrames = 480, kJarWait = 600, kJarTiles = 5 };  // A cloud bridge's life, the time from one throw to the next, and its length.

// Claim an overlapping normal sprite once per swing. The caller owns the mask.
static inline int OwSwingDamage(const OwToolDef *tool, uint16_t *hits, int slot) {
  uint16_t bit = 1u << slot;
  if (*hits & bit)
    return 0;
  *hits |= bit;
  return tool->damage;
}

// Ticket 037: frames to dig `block` with the selected hotbar item `selected_item`, or -1 when it cannot be
// dug at all (hardness 0). Weapons and picks below the block's tool_tier are very slow: iron by hand takes 32 s.
// Unmatched tools dig at bare-hand speed, which takes many seconds on rock: stone 8, copper 12.
enum { kOwHandRockSlow = 24 };
int OwDigFrames(uint8_t block, uint8_t selected_item);

#endif