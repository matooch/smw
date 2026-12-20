# 036 — Item and block registry

Phase: 3b/5 · Depends on: 030 · Branch: ow/036-item-registry · Status: todo

## Goal
One table describes every item id (blocks, materials, power-ups, tools): name, kind, stack size, dig hardness, icon
colors and game tile. The scattered switches use it, so a new block or item is one table row.

## Context
- Item ids are `uint8_t` (0 = empty). Today: `OwTile` 1-3 (`src/ow_world.h`), power-ups 16-18 (`src/ow_inv.h`,
  ticket 029: `OwItemPowerUp`, `OwItemIsBlock`).
- Switches to replace: `OwTileToMap16` / `OwMap16ToTile` (`src/ow_level.c`), `Icon` colors (`src/ow_hud.c`),
  the max stack in `OwInvAdd` (`src/ow_inv.c`, power-ups stack to 1 since 029), `OwItemPowerUp`, `OwItemIsBlock`.
- Generator v2 (ticket 034, another branch) numbers its materials `OwMat`: air 0, grass 1, dirt 2, stone 3, sand 4,
  gravel 5, clay 6, mud 7, snow 8, ice 9, copper ore 10, iron ore 11, silver ore 12, gold ore 13, gem 14, bedrock 15.
  Use the **same numbers** for those items so a generated tile is its item id.

## Files
- create: `src/ow_items.c`, `src/ow_items.h` (pure: no game headers), `tests/ow_items_test.c`
- edit: `src/ow_level.c`, `src/ow_hud.c` (`Icon` only), `src/ow_inv.c/.h` (use the table; keep the function names
  callers use), `Makefile` only if the test needs a source listed (CRLF: keep CRLF)
- do not touch: everything else

## Spec
```c
typedef enum OwKind { kKindNone, kKindBlock, kKindMaterial, kKindPowerUp, kKindTool } OwKind;
typedef struct OwItemDef {
  const char *name;      // upper case, <= 12 chars, drawn by the HUD font
  uint8_t kind, max_stack, hardness;  // hardness: dig frames with bare hands (0 = cannot dig, e.g. bedrock)
  uint8_t power_up;      // SMW power-up 1/2/3 for kKindPowerUp
  uint8_t tool_tier;     // picks: 1 copper .. 4 gold; ores/blocks: tier needed to dig (0 = any)
  uint16_t map16;        // game tile for blocks that have one today (0 = none yet)
  uint32_t body, edge;   // icon colors 0xAARRGGBB
} OwItemDef;
const OwItemDef *OwItem(uint8_t id);   // never NULL: unknown ids return a kKindNone row
```
Rows (ids fixed; hardness frames in brackets):
- 1 GRASS [8], 2 DIRT [8], 3 STONE [20] (keep today's map16 0x14A, 0x14E, 0x130 and icon colors)
- 4 SAND [6], 5 GRAVEL [10], 6 CLAY [10], 7 MUD [8], 8 SNOW [6], 9 ICE [14]
- 10 COPPER ORE [30, tier 0], 11 IRON ORE [40, tier 1], 12 SILVER ORE [50, tier 2], 13 GOLD ORE [60, tier 3],
  14 GEM [80, tier 4], 15 BEDROCK [0]
- 16 MUSHROOM, 17 CAPE, 18 FLOWER (power-ups 1, 2, 3; stack 1)
- 24 BENCH, 25 FURNACE, 26 BRICK, 27 GLASS (blocks, hardness 15; no map16 yet)
- 32 COPPER BAR, 33 IRON BAR, 34 SILVER BAR, 35 GOLD BAR (materials, stack 99)
- 48 COPPER PICK … 51 GOLD PICK (tools, stack 1, tool_tier 1-4)
Blocks without a map16 yet can be held and crafted but not placed (placing them does nothing), and the game's
`OwMap16ToTile` keeps returning only the three tiles that exist.

## Acceptance
- [ ] No warnings, `make test` passes. `ow_items_test`: ids above have the right kind/stack; unknown ids are kKindNone;
      every name fits 12 chars; map16 round-trips for 1-3; power-up mapping 16-18 → 1-3.
- [ ] The game is unchanged to play: `SMW_OW_GIVE=1 SMW_SHOT=300:/private/tmp/ow036.bmp:quit ./smw --open-world 1234`
      shows the same hotbar icons as before (convert to PNG, list the path).
- [ ] `SMW_OW_SELFCHECK=1 SMW_OW_WALK=1` for 30 s: only "ok" lines.

## Out of scope
Using hardness (037), recipes (038), new game tiles/art.

## Review (Claude, 2026-12-20)
Qwen (cc75fa8, b61ca5b). Verdict: **accept with fix.** The registry table, `OwItem` (never NULL) and its test are good. Map16, icons, stacking and the power-up/block helpers all read the table, and the frame shows the same hotbar as before.
- **Fix (1bf692b on ow/036-item-registry):** the save file's checker still accepted only the 3 blocks and the power-ups, so any crafted bar or pick (039) would make the save unloadable. It now accepts any registry item up to its stack size, and the save test round-trips a bar and a pick.
- **037 started from b61ca5b, before the fix:** merge ow/036-item-registry into the chain when reviewing 037.
