// Open-world item and block registry (ticket 036). Pure; see ow_items.h.
// The material ids 4-15 are generator v2's OwMat numbers (ticket 034): a generated tile
// is its item id. Ids 1-3 are the original OwTile ids (ticket 003) and 16-18 the power-up
// items (ticket 029), so those numbers never move.
// Ticket 102: materials 4-15 have no SMW art of their own yet; each wears a distinct stock tile of tileset 1 until the
// path B packs replace them (070b). The game makes every registry map16 collide as solid cement (LmHook_Modify...). Icon colors are original rectangle art
// (ticket 029): body over a darker edge; the HUD's grass icon adds its dirt band.
#include "ow_items.h"

// The row for ids with no item: empty name, nothing stackable, no colors, nothing drawable.
static const OwItemDef kNone = { "", kKindNone, 0, 0, 0, 0, 0, 0, 0 };

static const OwItemDef kTable[kOwItemIdMax + 1] = {
  [0] = kNone,
  [1] = { "GRASS", kKindBlock, 99, 8, 0, 0, 0x14A, 0xff5fb83cu, 0xff2f6a1au },
  [2] = { "DIRT", kKindBlock, 99, 8, 0, 0, 0x14E, 0xff8a5a30u, 0xff4a2d14u },
  [3] = { "STONE", kKindBlock, 99, 20, 0, 0, 0x130, 0xff8c8f96u, 0xff4b4e55u },
  [4] = { "SAND", kKindMaterial, 99, 6, 0, 0, 0x129, 0xffe0c060u, 0xffb09040u },
  [5] = { "GRAVEL", kKindMaterial, 99, 10, 0, 0, 0x141, 0xff9a8f80u, 0xff6a6156u },
  [6] = { "CLAY", kKindMaterial, 99, 10, 0, 0, 0x132, 0xffb06a4au, 0xff7a4630u },
  [7] = { "MUD", kKindMaterial, 99, 8, 0, 0, 0x12E, 0xff6a5230u, 0xff463418u },
  [8] = { "SNOW", kKindMaterial, 99, 6, 0, 0, 0x111, 0xffeef4f8u, 0xffb8c4ccu },
  [9] = { "ICE", kKindMaterial, 99, 14, 0, 0, 0x12C, 0xffa8d8f0u, 0xff6898b8u },
  [10] = { "COPPER ORE", kKindMaterial, 99, 30, 0, 0, 0x16D, 0xff8c8f96u, 0xffc06830u },
  [11] = { "IRON ORE", kKindMaterial, 99, 40, 0, 1, 0x16C, 0xff8c8f96u, 0xffa8b0b8u },
  [12] = { "SILVER ORE", kKindMaterial, 99, 50, 0, 2, 0x131, 0xff8c8f96u, 0xffd0d8e0u },
  [13] = { "GOLD ORE", kKindMaterial, 99, 60, 0, 3, 0x16B, 0xff8c8f96u, 0xffe0b020u },
  [14] = { "GEM", kKindMaterial, 99, 80, 0, 4, 0x16A, 0xff40c0d0u, 0xff207080u },
  [15] = { "BEDROCK", kKindMaterial, 99, 0, 0, 0, 0x143, 0xff303038u, 0xff18181cu },
  [16] = { "MUSHROOM", kKindPowerUp, 1, 0, 1, 0, 0, 0xffd82800u, 0xff801000u },
  [17] = { "CAPE", kKindPowerUp, 1, 0, 2, 0, 0, 0xffffd800u, 0xffb09000u },
  [18] = { "FLOWER", kKindPowerUp, 1, 0, 3, 0, 0, 0xffff8c00u, 0xff5fb83cu },
  [19] = kNone,
  [20] = { "TORCH", kKindMaterial, 99, 0, 0, 0, 0, 0xffff8c00u, 0xff684018u },
  [21] = kNone,
  [22] = kNone,
  [23] = kNone,
  [24] = { "BENCH", kKindBlock, 99, 15, 0, 0, 0, 0xffa06830u, 0xff684018u },
  [25] = { "FURNACE", kKindBlock, 99, 15, 0, 0, 0, 0xffd05020u, 0xff802810u },
  [26] = { "BRICK", kKindBlock, 99, 15, 0, 0, 0, 0xffb04830u, 0xff702818u },
  [27] = { "GLASS", kKindBlock, 99, 15, 0, 0, 0, 0xffc8e8f0u, 0xff88b0c0u },
  [28] = kNone,
  [29] = kNone,
  [30] = kNone,
  [31] = kNone,
  [32] = { "COPPER BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffd08040u, 0xff905020u },
  [33] = { "IRON BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffb0b8c0u, 0xff707880u },
  [34] = { "SILVER BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffe0e8f0u, 0xffa0a8b0u },
  [35] = { "GOLD BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffe8c030u, 0xffa88010u },
  [36] = kNone,
  [37] = kNone,
  [38] = kNone,
  [39] = kNone,
  [40] = kNone,
  [41] = kNone,
  [42] = kNone,
  [43] = kNone,
  [44] = kNone,
  [45] = kNone,
  [46] = kNone,
  [47] = kNone,
  [48] = { "COPPER PICK", kKindTool, 1, 0, 0, 1, 0, 0xffd08040u, 0xff604020u },
  [49] = { "IRON PICK", kKindTool, 1, 0, 0, 2, 0, 0xffb0b8c0u, 0xff606870u },
  [50] = { "SILVER PICK", kKindTool, 1, 0, 0, 3, 0, 0xffe0e8f0u, 0xff909aa4u },
  [51] = { "GOLD PICK", kKindTool, 1, 0, 0, 4, 0, 0xffe8c030u, 0xffa07808u },
};

const OwItemDef *OwItem(uint8_t id) {
  return id <= kOwItemIdMax ? &kTable[id] : &kNone;
}

// Ticket 037: bare hands are tool tier 0; only kKindTool items carry a tier.
int OwDigFrames(uint8_t block, uint8_t selected_item) {
  const OwItemDef *b = OwItem(block);
  if (!b->hardness)
    return -1;
  uint8_t tier = OwItem(selected_item)->kind == kKindTool ? OwItem(selected_item)->tool_tier : 0;
  if (b->tool_tier > tier)
    return -1;
  int frames = b->hardness / (1 + tier);
  return frames < 2 ? 2 : frames;
}