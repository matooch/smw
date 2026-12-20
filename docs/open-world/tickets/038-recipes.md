# 038 — Recipes and pure crafting

Phase: 5 · Depends on: 036 · Branch: ow/038-recipes · Status: todo

## Goal
A recipe table and pure functions that check and perform a craft on an inventory. No UI yet (039).

## Context
- `src/ow_inv.h` (`OwInv`, `OwInvAdd`), `src/ow_items.h` (036: ids and names).
- Pure module + test, like `src/ow_inv.c` / `tests/ow_inv_test.c`.

## Files
- create: `src/ow_craft.c`, `src/ow_craft.h`, `tests/ow_craft_test.c`
- do not touch: everything else (Makefile only if the test needs a source listed; keep CRLF)

## Spec
```c
enum { kStationNone = 0, kStationBench = 1, kStationFurnace = 2 };
typedef struct OwRecipe { uint8_t out, out_count, station; uint8_t in[3], in_count[3]; } OwRecipe;  // in 0 = unused
extern const OwRecipe kOwRecipes[]; extern const int kOwRecipeCount;
int  OwInvCount(const OwInv *v, uint8_t item);                     // over all 32 slots
bool OwCanCraft(const OwInv *v, const OwRecipe *r, uint8_t stations);  // stations: bitmask of 1 << station
// Removes inputs (from the bag first, then the hotbar, last slots first) and adds the output; false and no change if
// it cannot craft or the output has no room (check room before removing anything).
bool OwCraft(OwInv *v, const OwRecipe *r, uint8_t stations);
```
Recipes (tune freely, keep these):
- BENCH ← 8 STONE + 4 DIRT (no station); FURNACE ← 20 STONE (bench)
- COPPER/IRON/SILVER/GOLD BAR ← 3 of its ore (furnace)
- BRICK x2 ← 2 CLAY (furnace); GLASS ← 2 SAND (furnace)
- COPPER PICK ← 6 COPPER BAR (bench); IRON PICK ← 6 IRON BAR + 1 COPPER PICK (bench); SILVER / GOLD likewise
- MUSHROOM ← 2 COPPER BAR + 1 MUD (bench); FLOWER ← 3 GOLD BAR + 1 GEM (bench); CAPE ← 4 SILVER BAR + 1 GEM (bench)

## Acceptance
- [ ] No warnings, `make test` passes. Tests: can/can't with missing inputs; station mask respected; inputs removed
      exactly; output added; full inventory → false and unchanged; consuming a pick input for the next tier; every
      recipe's ids exist in the registry (`OwItem(id)->kind != kKindNone`).

## Out of scope
The crafting screen (039), station blocks in the world.

## Review (Claude, 2026-12-20)
Qwen (29b2da2). Verdict: **accept.** The recipe table and pure `OwCanCraft`/`OwCraft` are table-driven with station masks, and tests cover missing inputs, stations, a full inventory and the pick chain. `make test` passes.
