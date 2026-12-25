#ifndef OW_CRAFT_H
#define OW_CRAFT_H

// Open-world recipes and pure crafting (ticket 038). Pure: no game headers, unit-tested in
// tests/ow_craft_test.c. The recipe table (src/ow_craft.c) lists what a station turns
// materials into; OwCanCraft / OwCraft check and perform one craft on an inventory (015).
#include <stdint.h>
#include <stdbool.h>
#include "ow_inv.h"

// Crafting stations. kStationNone: the recipe needs no station (crafts anywhere).
enum { kStationNone = 0, kStationBench = 1, kStationFurnace = 2, kStationAnvil, kStationPot, kStationCharm, kStationCount };

// World column and window row, as for OwTileAt.
uint8_t OwStationsNear(int x, int y, uint8_t (*tile)(int, int));
const char *OwStationName(uint8_t station);
uint8_t OwStationBlock(uint8_t station);
uint8_t OwStationIndex(uint8_t tile);
uint8_t OwStationOf(uint8_t tile);  // Its bit in the masks below, or 0.

// One recipe: `out_count` of `out` from up to 3 inputs (in[i] 0 = unused). `station` is a
// kStation* value; `stations` masks in OwCanCraft / OwCraft carry 1 << station for each
// station in range (a kStationNone recipe ignores the mask).
typedef struct OwRecipe {
  uint8_t out, out_count, station;
  uint8_t in[3], in_count[3];
} OwRecipe;

extern const OwRecipe kOwRecipes[];
extern const int kOwRecipeCount;
bool OwRecipeVisible(uint8_t out);

// Total of `item` over all 32 slots (hotbar and bag).
int OwInvCount(const OwInv *v, uint8_t item);
// Caller checks the count first. Consume bag stacks before hotbar stacks.
void OwInvRemove(OwInv *v, uint8_t item, uint8_t n);
// Ticket 218: crafting stops at 7 hearts, those carried counted; only dungeons give more.
bool OwHeartLimit(const OwInv *v, int out, int max_hp);
// True when the station bit for r->station is set (or r needs none) and every input's count
// is present in `v`.
bool OwCanCraft(const OwInv *v, const OwRecipe *r, uint8_t stations);
// Crafts r: removes the inputs (bag first, then the hotbar, last slots first) and adds the
// output. False and no change when it cannot craft or the output has no room (room is
// checked before anything is removed).
bool OwCraft(OwInv *v, const OwRecipe *r, uint8_t stations);

#endif