// Open-world item and block registry (ticket 036). Pure; see ow_items.h.
// The material ids 4-15 are generator v2's OwMat numbers (ticket 034): a generated tile
// is its item id. Ids 1-3 are the original OwTile ids (ticket 003) and 16-18 the power-up
// items (ticket 029), so those numbers never move.
// Ticket 102: materials 4-15 have no SMW art of their own yet; each wears a distinct stock tile of tileset 1 until the
// path B packs replace them (070b). The game makes every registry map16 collide as solid cement (LmHook_Modify...). Icon colors are original rectangle art
// (ticket 029): body over a darker edge; the HUD's grass icon adds its dirt band.
#include "ow_items.h"
#include "ow_world.h"

enum { SOFT = 1, WOOD = 2, STONE = 4, PICK = SOFT | STONE, ROCK = 8 };  // ROCK: needs a pick to be worth digging.
#define DIG(type, mask) { kToolDig, type, 16, 9, 1, 0, mask }  // Ticket 210: damage 1, reach 16; the swing hits enemies as it digs.

// The row for ids with no item: empty name, nothing stackable, no colors, nothing drawable.
static const OwItemDef kNone = { "", kKindNone, 0, 0, 0, 0, 0, 0, 0 };

static const OwItemDef kTable[kOwItemIdMax + 1] = {
  [0] = kNone,
  [1] = { "GRASS", kKindBlock, 99, 8, 0, 0, 0x14A, 0xff5fb83cu, 0xff2f6a1au, .dig_groups = SOFT },
  [2] = { "DIRT", kKindBlock, 99, 8, 0, 0, 0x14E, 0xff8a5a30u, 0xff4a2d14u, .dig_groups = SOFT },
  [3] = { "STONE", kKindBlock, 99, 20, 0, 0, 0x130, 0xff8c8f96u, 0xff4b4e55u, .dig_groups = STONE | ROCK },
  [4] = { "SAND", kKindBlock, 99, 6, 0, 0, 0x129, 0xffe0c060u, 0xffb09040u, .dig_groups = SOFT },
  [5] = { "GRAVEL", kKindBlock, 99, 10, 0, 0, 0x141, 0xff9a8f80u, 0xff6a6156u, .dig_groups = SOFT },
  [6] = { "CLAY", kKindBlock, 99, 10, 0, 0, 0x133, 0xffb06a4au, 0xff7a4630u, .dig_groups = SOFT },
  [7] = { "MUD", kKindBlock, 99, 8, 0, 0, 0x12E, 0xff6a5230u, 0xff463418u, .dig_groups = SOFT },
  [8] = { "SNOW", kKindBlock, 99, 6, 0, 0, 0x111, 0xffeef4f8u, 0xffb8c4ccu, .dig_groups = SOFT },
  [9] = { "ICE", kKindBlock, 99, 14, 0, 0, 0x12C, 0xffa8d8f0u, 0xff6898b8u, .dig_groups = STONE },
  [10] = { "COPPER ORE", kKindMaterial, 99, 30, 0, 0, 0x16D, 0xff8c8f96u, 0xffc06830u, .dig_groups = STONE | ROCK },
  [11] = { "IRON ORE", kKindMaterial, 99, 40, 0, 1, 0x16C, 0xff8c8f96u, 0xffa8b0b8u, .dig_groups = STONE | ROCK },
  [12] = { "SILVER ORE", kKindMaterial, 99, 50, 0, 2, 0x131, 0xff8c8f96u, 0xffd0d8e0u, .dig_groups = STONE | ROCK },
  [13] = { "GOLD ORE", kKindMaterial, 99, 60, 0, 3, 0x16B, 0xff8c8f96u, 0xffe0b020u, .dig_groups = STONE | ROCK },
  [14] = { "GEM", kKindMaterial, 99, 80, 0, 4, 0x16A, 0xff40c0d0u, 0xff207080u, .dig_groups = STONE | ROCK },
  [15] = { "BEDROCK", kKindMaterial, 99, 0, 0, 0, 0x143, 0xff303038u, 0xff18181cu, .dig_groups = STONE },
  [16] = { "MUSHROOM", kKindPowerUp, 1, 0, 1, 0, 0, 0xffd82800u, 0xff801000u },
  [17] = { "CAPE", kKindPowerUp, 1, 0, 2, 0, 0, 0xffffd800u, 0xffb09000u },
  [18] = { "FLOWER", kKindPowerUp, 1, 0, 3, 0, 0, 0xffff8c00u, 0xff5fb83cu },
  [kMatCoal] = { "COAL", kKindBlock, 99, 25, 0, 0, 0x169, 0xff484859u, 0xff181822u, .dig_groups = STONE | ROCK },
  [kOwTorch] = { "TORCH", kKindBlock, 99, 1, 0, 0, 0x6a, 0xffff8c00u, 0xff684018u },
  [21] = kNone,
  [kOwStrongholdKey] = { "FORT KEY", kKindMaterial, 99, 0, 0, 0, 0, 0xffffd85cu, 0xff493421u },
  [23] = { "WOOD", kKindMaterial, 99, 16, 0, 0, 0x6e, 0xffb3784du, 0xff463653u, .dig_groups = WOOD },
  [24] = { "BENCH", kKindBlock, 99, 15, 0, 0, 0x137, 0xffa06830u, 0xff684018u, .dig_groups = WOOD | STONE },
  [25] = { "FURNACE", kKindBlock, 99, 15, 0, 0, 0x138, 0xffd05020u, 0xff802810u, .dig_groups = STONE },
  [26] = { "BRICK", kKindBlock, 99, 15, 0, 0, 0x139, 0xffb04830u, 0xff702818u, .dig_groups = STONE },
  [kOwItemGlass] = { "GLASS", kKindBlock, 99, 15, 0, 0, 0x136, 0xffc8e8f0u, 0xff88b0c0u, .dig_groups = STONE },
  [kOwItemHammer] = { "HAMMER", kKindTool, 1, 0, 0, 0, 0, 0xffb0b8c0u, 0xff404858u, { kToolThrow, kDigNone, 0, 0, 2 } },
  [kOwItemBoomerang] = { "BOOMERANG", kKindTool, 1, 0, 0, 0, 0, 0xffcdf6ffu, 0xff264472u, { kToolThrow, kDigNone, 96, 0, 1 } },
  [kOwItemBomb] = { "BOMB", kKindTool, 20, 0, 0, 0, 0, 0xff42425cu, 0xff131326u, { kToolBomb, kDigNone, 32, 0, 3 } },
  [31] = { "NOVA ORE", kKindMaterial, 99, 90, 0, 4, 0x167, 0xffc08affu, 0xff463653u, .dig_groups = STONE | ROCK },
  [32] = { "COPPER BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffd08040u, 0xff905020u },
  [33] = { "IRON BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffb0b8c0u, 0xff707880u },
  [34] = { "SILVER BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffe0e8f0u, 0xffa0a8b0u },
  [35] = { "GOLD BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffe8c030u, 0xffa88010u },
  [36] = { "COPPER SWORD", kKindTool, 1, 0, 0, 1, 0, 0xffd08040u, 0xff604020u, { kToolMelee, kDigNone, 18, 9, 1, 32, 0 } },
  [37] = { "IRON SWORD", kKindTool, 1, 0, 0, 2, 0, 0xffb0b8c0u, 0xff606870u, { kToolMelee, kDigNone, 18, 9, 2, 32, 0 } },
  [38] = { "SILVER SWORD", kKindTool, 1, 0, 0, 3, 0, 0xffe0e8f0u, 0xff909aa4u, { kToolMelee, kDigNone, 18, 9, 3, 32, 0 } },
  [39] = { "GOLD SWORD", kKindTool, 1, 0, 0, 4, 0, 0xffe8c030u, 0xffa07808u, { kToolMelee, kDigNone, 18, 9, 4, 32, 0 } },
  [40] = { "COP. SHOVEL", kKindTool, 1, 0, 0, 1, 0, 0xffd08040u, 0xff604020u, DIG(kDigShovel, SOFT) },
  [41] = { "IRON SHOVEL", kKindTool, 1, 0, 0, 2, 0, 0xffb0b8c0u, 0xff606870u, DIG(kDigShovel, SOFT) },
  [42] = { "SIL. SHOVEL", kKindTool, 1, 0, 0, 3, 0, 0xffe0e8f0u, 0xff909aa4u, DIG(kDigShovel, SOFT) },
  [43] = { "GOLD SHOVEL", kKindTool, 1, 0, 0, 4, 0, 0xffe8c030u, 0xffa07808u, DIG(kDigShovel, SOFT) },
  [44] = { "COPPER AXE", kKindTool, 1, 0, 0, 1, 0, 0xffd08040u, 0xff604020u, DIG(kDigAxe, WOOD) },
  [45] = { "IRON AXE", kKindTool, 1, 0, 0, 2, 0, 0xffb0b8c0u, 0xff606870u, DIG(kDigAxe, WOOD) },
  [46] = { "SILVER AXE", kKindTool, 1, 0, 0, 3, 0, 0xffe0e8f0u, 0xff909aa4u, DIG(kDigAxe, WOOD) },
  [47] = { "GOLD AXE", kKindTool, 1, 0, 0, 4, 0, 0xffe8c030u, 0xffa07808u, DIG(kDigAxe, WOOD) },
  [48] = { "COPPER PICK", kKindTool, 1, 0, 0, 1, 0, 0xffd08040u, 0xff604020u, DIG(kDigPick, PICK) },
  [49] = { "IRON PICK", kKindTool, 1, 0, 0, 2, 0, 0xffb0b8c0u, 0xff606870u, DIG(kDigPick, PICK) },
  [50] = { "SILVER PICK", kKindTool, 1, 0, 0, 3, 0, 0xffe0e8f0u, 0xff909aa4u, DIG(kDigPick, PICK) },
  [51] = { "GOLD PICK", kKindTool, 1, 0, 0, 4, 0, 0xffe8c030u, 0xffa07808u, DIG(kDigPick, PICK) },
  [52] = { "PLANK", kKindBlock, 99, 15, 0, 0, 0x134, 0xff75c8eau, 0xff463653u, .dig_groups = WOOD },
  [53] = { "ROOF", kKindBlock, 99, 15, 0, 0, 0x135, 0xffee8595u, 0xff463653u, .dig_groups = WOOD },
  [54] = { "WOOD WALL", kKindBlock, 99, 15, 0, 0, 0x60, 0xffc08affu, 0xff463653u, .dig_groups = WOOD },
  [55] = { "DOOR", kKindBlock, 99, 15, 0, 0, 0x61, 0xffe1d3acu, 0xff463653u, .dig_groups = WOOD },
  [56] = { "BED", kKindBlock, 99, 15, 0, 0, 0x62, 0xffda9564u, 0xff463653u, .dig_groups = WOOD },
  [57] = { "CHEST", kKindBlock, 99, 15, 0, 0, 0x63, 0xffa4db75u, 0xff463653u, .dig_groups = WOOD },
  [58] = kNone,  // Protected village structures.
  [kMatStalk] = { "STALK", kKindMaterial, 99, 12, 0, 0, 0, 0xfff0d998u, 0xffaa7946u, .dig_groups = WOOD },
  [kMatCap] = { "CAP", kKindMaterial, 99, 8, 0, 0, 0, 0xffed5748u, 0xff913635u, .dig_groups = WOOD },
  [61] = kNone, [62] = kNone, [63] = kNone,
  [64] = { "KEY 1", kKindKey, 1, 0, 0, 0, 0, 0xffff7666u, 0xff493421u },
  [65] = { "KEY 2", kKindKey, 1, 0, 0, 0, 0, 0xffffa052u, 0xff493421u },
  [66] = { "KEY 3", kKindKey, 1, 0, 0, 0, 0, 0xffffd85cu, 0xff493421u },
  [67] = { "KEY 4", kKindKey, 1, 0, 0, 0, 0, 0xff76dc88u, 0xff493421u },
  [68] = { "KEY 5", kKindKey, 1, 0, 0, 0, 0, 0xff62ddedu, 0xff493421u },
  [69] = { "KEY 6", kKindKey, 1, 0, 0, 0, 0, 0xff91aaffu, 0xff493421u },
  [70] = { "KEY 7", kKindKey, 1, 0, 0, 0, 0, 0xffef93edu, 0xff493421u },
  [71] = { "NOVA BAR", kKindMaterial, 99, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [72] = { "NOVA SWORD", kKindTool, 1, 0, 0, 5, 0, 0xffc08affu, 0xff463653u, { kToolMelee, kDigNone, 32, 13, 8, 32, 0 } },
  [73] = { "NOVA SHOVEL", kKindTool, 1, 0, 0, 5, 0, 0xffc08affu, 0xff463653u, DIG(kDigShovel, SOFT) },
  [74] = { "NOVA AXE", kKindTool, 1, 0, 0, 5, 0, 0xffc08affu, 0xff463653u, DIG(kDigAxe, WOOD) },
  [75] = { "NOVA PICK", kKindTool, 1, 0, 0, 5, 0, 0xffc08affu, 0xff463653u, DIG(kDigPick, PICK) },
  [76] = { "COPPER HELM", kKindHelm, 1, 0, 0, 0, 0, 0xffd08040u, 0xff463653u },
  [77] = { "IRON HELM", kKindHelm, 1, 0, 0, 0, 0, 0xffb0b8c0u, 0xff463653u },
  [78] = { "SILVER HELM", kKindHelm, 1, 0, 0, 0, 0, 0xffe0e8f0u, 0xff463653u },
  [79] = { "GOLD HELM", kKindHelm, 1, 0, 0, 0, 0, 0xffe8c030u, 0xff463653u },
  [80] = { "NOVA HELM", kKindHelm, 1, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [81] = { "COPPER VEST", kKindVest, 1, 0, 0, 0, 0, 0xffd08040u, 0xff463653u },
  [82] = { "IRON VEST", kKindVest, 1, 0, 0, 0, 0, 0xffb0b8c0u, 0xff463653u },
  [83] = { "SILVER VEST", kKindVest, 1, 0, 0, 0, 0, 0xffe0e8f0u, 0xff463653u },
  [84] = { "GOLD VEST", kKindVest, 1, 0, 0, 0, 0, 0xffe8c030u, 0xff463653u },
  [85] = { "NOVA VEST", kKindVest, 1, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [86] = { "HOE", kKindMaterial, 1, 0, 0, 0, 0, 0xfff9c354u, 0xff463653u },
  [87] = { "WATER CAN", kKindMaterial, 1, 0, 0, 0, 0, 0xff75c8eau, 0xff463653u },
  [kOwItemSlingshot] = { "SLINGSHOT", kKindTool, 1, 0, 0, 0, 0, 0xffee8595u, 0xff463653u, { kToolThrow, kDigNone, 160, 0, 1 } },
  [kOwItemFrostBomb] = { "FROST BOMB", kKindTool, 99, 0, 0, 0, 0, 0xffc08affu, 0xff463653u, { kToolBomb, kDigNone, 32, 0, 0 } },
  [90] = { "FIBER", kKindMaterial, 99, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [91] = { "SHELL", kKindMaterial, 99, 0, 0, 0, 0, 0xffda9564u, 0xff463653u },
  [92] = { "WING", kKindMaterial, 99, 0, 0, 0, 0, 0xffa4db75u, 0xff463653u },
  [93] = { "BONE", kKindMaterial, 99, 0, 0, 0, 0, 0xfff9c354u, 0xff463653u },
  [94] = { "WISP", kKindMaterial, 99, 0, 0, 0, 0, 0xff75c8eau, 0xff463653u },
  [95] = { "EMBER", kKindMaterial, 99, 0, 0, 0, 0, 0xffee8595u, 0xff463653u },
  [96] = { "SCALE", kKindMaterial, 99, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [97] = { "PEARL", kKindMaterial, 99, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [98] = { "CLOUD", kKindMaterial, 99, 0, 0, 0, 0, 0xffda9564u, 0xff463653u },
  [99] = { "STONE BRICK", kKindBlock, 99, 15, 0, 0, 0x166, 0xffa4db75u, 0xff463653u, .dig_groups = STONE | ROCK },
  [100] = { "FENCE", kKindBlock, 99, 15, 0, 0, 0x165, 0xfff9c354u, 0xff463653u, .dig_groups = WOOD },
  [101] = { "LAMP", kKindBlock, 99, 15, 0, 0, 0x6b, 0xff75c8eau, 0xff463653u, .dig_groups = STONE },
  [102] = { "SIGN", kKindBlock, 99, 15, 0, 0, 0x6c, 0xffee8595u, 0xff463653u, .dig_groups = WOOD },
  [103] = { "ROPE", kKindBlock, 99, 15, 0, 0, 0x6d, 0xffc08affu, 0xff463653u, .dig_groups = WOOD },
  [104] = { "ANVIL", kKindBlock, 99, 15, 0, 0, 0x164, 0xffe1d3acu, 0xff463653u, .dig_groups = STONE },
  [105] = { "COOK POT", kKindBlock, 99, 15, 0, 0, 0x163, 0xffda9564u, 0xff463653u, .dig_groups = STONE },
  [106] = { "CHARM TABLE", kKindBlock, 99, 15, 0, 0, 0x162, 0xffa4db75u, 0xff463653u, .dig_groups = WOOD },
  [107] = { "TOWN BANNER", kKindBlock, 99, 15, 0, 0, 0x7a, 0xfff9c354u, 0xff463653u, .dig_groups = WOOD },
  [108] = { "TROUGH", kKindBlock, 99, 15, 0, 0, 0x78, 0xff75c8eau, 0xff463653u, .dig_groups = WOOD },
  [109] = { "NEST", kKindBlock, 99, 15, 0, 0, 0x79, 0xffee8595u, 0xff463653u, .dig_groups = WOOD },
  [110] = { "BERRIES", kKindMaterial, 99, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [111] = { "ROOT", kKindMaterial, 99, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [112] = { "GRAIN", kKindMaterial, 99, 0, 0, 0, 0, 0xffda9564u, 0xff463653u },
  [113] = { "GLOWCAP", kKindMaterial, 99, 0, 0, 0, 0, 0xffa4db75u, 0xff463653u },
  [114] = { "BREAD", kKindMaterial, 99, 0, 0, 0, 0, 0xfff9c354u, 0xff463653u },
  [115] = { "STEW", kKindMaterial, 99, 0, 0, 0, 0, 0xff75c8eau, 0xff463653u },
  [116] = { "BERRY PIE", kKindMaterial, 99, 0, 0, 0, 0, 0xffee8595u, 0xff463653u },
  [117] = { "MINER SOUP", kKindMaterial, 99, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [118] = { "SHELL BROTH", kKindMaterial, 99, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [119] = { "SNOW CONE", kKindMaterial, 99, 0, 0, 0, 0, 0xffda9564u, 0xff463653u },
  [120] = { "HATCH FEED", kKindMaterial, 99, 0, 0, 0, 0, 0xffa4db75u, 0xff463653u },
  [121] = { "COMPOST", kKindMaterial, 99, 0, 0, 0, 0, 0xfff9c354u, 0xff463653u },
  [122] = { "TREE SEED", kKindMaterial, 99, 0, 0, 0, 0, 0xff75c8eau, 0xff463653u },
  [123] = { "SPORE", kKindMaterial, 99, 0, 0, 0, 0, 0xffee8595u, 0xff463653u },
  [124] = { "FIRE SEED", kKindMaterial, 99, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [125] = { "ICE SEED", kKindMaterial, 99, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [kOwItemIceFlower] = { "ICE FLOWER", kKindPowerUp, 1, 0, 3, 0, 0, 0xffda9564u, 0xff463653u },
  [kOwItemSwiftShoes] = { "SWIFT SHOES", kKindAccessory, 1, 0, 0, 0, 0, 0xffa4db75u, 0xff463653u },
  [kOwItemLantern] = { "LANTERN", kKindAccessory, 1, 0, 0, 0, 0, 0xfff9c354u, 0xff463653u },
  [kOwItemMinerCharm] = { "MINER CHARM", kKindAccessory, 1, 0, 0, 0, 0, 0xff75c8eau, 0xff463653u },
  [kOwItemReedMask] = { "REED MASK", kKindAccessory, 1, 0, 0, 0, 0, 0xffee8595u, 0xff463653u },
  [kOwItemFrostCharm] = { "FROST CHARM", kKindAccessory, 1, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [kOwItemHeavyBoots] = { "HEAVY BOOTS", kKindAccessory, 1, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [kOwItemBounceCap] = { "BOUNCE CAP", kKindTool, 1, 0, 0, 0, 0, 0xffda9564u, 0xff463653u, .tool = { .kind = kToolCap } },
  [kOwItemTideCharm] = { "TIDE CHARM", kKindAccessory, 1, 0, 0, 0, 0, 0xffa4db75u, 0xff463653u },
  [kOwItemCloudJar] = { "CLOUD JAR", kKindTool, 1, 0, 0, 0, 0, 0xfff9c354u, 0xff463653u, .tool = { .kind = kToolCap } },
  [kOwItemGhostLamp] = { "GHOST LAMP", kKindAccessory, 1, 0, 0, 0, 0, 0xff75c8eau, 0xff463653u },
  [kOwItemWideGlove] = { "WIDE GLOVE", kKindAccessory, 1, 0, 0, 0, 0, 0xffee8595u, 0xff463653u },
  [kOwItemEmberCloak] = { "EMBER CLOAK", kKindAccessory, 1, 0, 0, 0, 0, 0xffc08affu, 0xff463653u },
  [kOwItemLastLight] = { "LAST LIGHT", kKindAccessory, 1, 0, 0, 0, 0, 0xffe1d3acu, 0xff463653u },
  [kOwItemTrowel] = { "TROWEL", kKindMaterial, 1, 0, 0, 0, 0, 0xffda9564u, 0xff463653u },
  [141] = { "SPOTTED EGG", kKindMaterial, 1, 0, 0, 0, 0, 0xffa4db75u, 0xff463653u },
  [kOwItemWoodPick] = { "WOOD PICK", kKindTool, 1, 0, 0, 0, 0, 0xffb3784du, 0xff463653u, DIG(kDigPick, PICK) },  // Tier 0: digs stone at its base speed.
  [kOwItemPipe] = { "PIPE", kKindBlock, 99, 20, 0, 0, 0x15f, 0xfff23d55u, 0xff463653u, .dig_groups = STONE },  // Placed as 2 x 2 cells of kMatPipe.
  [kOwItemStoneWall] = { "STONE WALL", kKindMaterial, 99, 0, 0, 0, 0, 0xff5a5d78u, 0xff2d243eu },
  [145] = { "BRICK WALL", kKindMaterial, 99, 0, 0, 0, 0, 0xff7d3646u, 0xff2d243eu },
  [146] = { "S.BRICK WALL", kKindMaterial, 99, 0, 0, 0, 0, 0xff5a5d78u, 0xff2d243eu },
  [147] = { "SAND WALL", kKindMaterial, 99, 0, 0, 0, 0, 0xffa07a58u, 0xff573143u },
  [kMatDoorShut] = { "", .map16 = 0x160 },  // A tile, never an item.
  [kOwItemBlueprint] = { "BLUEPRINT", kKindMaterial, 1, 0, 0, 0, 0, 0xff5e70ecu, 0xff363289u },
  [kOwItemWindow] = { "WINDOW", kKindMaterial, 99, 0, 0, 0, 0, 0xffc77a42u, 0xff74374au },
  [kOwItemLifeHeart] = { "LIFE HEART", kKindMaterial, 9, 0, 0, 0, 0, 0xfff23d55u, 0xff98224eu },
};

const OwItemDef *OwItem(uint8_t id) {
  return id <= kOwItemIdMax ? &kTable[id] : &kNone;
}

int OwDigFrames(uint8_t block, uint8_t selected_item) {
  const OwItemDef *b = OwItem(block), *item = OwItem(selected_item);
  const OwToolDef *tool = &item->tool;
  int pick = tool->dig_kind == kDigPick ? item->tool_tier : 0;
  if (tool->kind == kToolBomb || !b->hardness)
    return -1;
  // Weapons, and picks too weak for an ore, get there in the end: longer for every tier that is missing.
  int missing = b->tool_tier > pick ? b->tool_tier - pick : 0;
  if (missing || tool->kind == kToolMelee || tool->kind == kToolThrow)
    return b->hardness * kOwHandRockSlow * (1 + missing);
  if (!(tool->fast_groups & b->dig_groups))
    return b->hardness * (b->dig_groups & ROCK ? kOwHandRockSlow : 1);
  // Specialists beat same-tier picks even on soft blocks where picks hit their two-frame floor.
  int frames = b->hardness / (1 + (pick ? pick : 2 * item->tool_tier));
  int minimum = pick ? 2 : 1;
  return frames < minimum ? minimum : frames;
}
