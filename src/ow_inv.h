#ifndef OW_INV_H
#define OW_INV_H

// Open-world inventory (ticket 015). Pure: no game headers, unit-tested in tests/ow_inv_test.c.
// 32 slots per player: 0-7 hotbar, 8-31 bag. Item ids are the registry's (src/ow_items.h,
// ticket 036): 1-3 the original tiles, 16-18 the power-up items (ticket 029), 0 = empty.
#include <stdint.h>
#include <stdbool.h>
#include "ow_world.h"

enum { kOwHotbar = 8, kOwSlots = 32, kOwMaxStack = 99, kOwGearCells = 5, kOwChordFrames = 4 };
enum { kOwBtnL = 1, kOwBtnR = 2 };
// Power-up items (ticket 029): the SMW power-up each gives, through OwItemPowerUp. They never stack.
enum { kOwItemMushroom = 16, kOwItemCape, kOwItemFlower };
// Materials and tools used by tests and the dig code (ticket 037); ids from src/ow_items.c.
enum { kOwItemTorch = kOwTorch };
enum { kOwItemIronOre = 11, kOwItemGem = 14, kOwBedrock = 15, kOwBench = 24, kOwItemCopperPick = 48, kOwItemGoldPick = 51 };

// All uint8, no padding: saved and hashed as raw bytes.
typedef struct OwInv {
  uint8_t item[kOwSlots];
  uint8_t count[kOwSlots];
  uint8_t selected;    // Hotbar index 0-7.
  uint8_t open;        // Inventory-open flag.
  uint8_t prev;        // L/R held last frame (kOwBtn*).
  uint8_t age[2];      // Frames since L / R went down (saturating).
  uint8_t chorded;     // This L/R gesture was a chord: releases move nothing.
  uint8_t cursor;      // Inventory screen cursor, slot 0-31 (row = cursor / 8; row 0 is the hotbar) or 32..36 = power, helm, vest, two accessories.
  uint8_t hitem, hcount;  // Stack held by the screen's Y pick-up (hcount 0 = nothing held).
  uint8_t quiet;       // B closed the screen: the game gets no input until B is released (no jump).
  uint8_t helm, vest;
  uint8_t equip;       // Equip slot (ticket 029): an item id, 0 = none. Its power-up is worn every frame.
  uint8_t page;        // Screen page (ticket 039): 0 inventory, 1 crafting.
  uint8_t rcursor;     // Crafting page (ticket 039): recipe index into kOwRecipes, wrapping.
  uint8_t acc[2];      // Worn accessories (ticket 085), never two of a kind.
  uint8_t pound;       // Heavy boots: on the way down in a ground pound.
} OwInv;

// The SMW power-up an item gives: 1 mushroom (big), 2 cape, 3 fire flower; 0 (small) for anything else.
uint8_t OwItemPowerUp(uint8_t item);
// True for placeable block items with a registry Map16 number.
bool OwItemIsBlock(uint8_t item);

// One block of `item` into a matching non-full stack (hotbar first), else the first empty slot (hotbar first).
// False if everything is full (the block is lost).
bool OwInvAdd(OwInv *v, uint8_t item);
// Item of the selected hotbar slot (0 if empty).
uint8_t OwInvSelectedItem(const OwInv *v);
// Removes one block from the selected slot. False if it is empty.
bool OwInvTakeSelected(OwInv *v);
// Once per frame with the held L/R bits. L+R pressed within kOwChordFrames of each other toggles `open` (on the
// frame the second goes down); a lone L / R moves the selection left / right (wrapping) when released.
void OwInvInput(OwInv *v, uint8_t lr);

// Down from row 3 reaches the equipment row. Left/right cycle its cells.
int OwArmor(const OwInv *v);
bool OwWears(const OwInv *v, uint8_t accessory);
// Puts a new accessory on if a slot is free, else into the bag. False if there is no room at all.
bool OwInvWear(OwInv *v, uint8_t accessory);
void OwInvCursor(OwInv *v, int dx, int dy);
// Y: pick up the cursor's stack, or drop the held stack there: into an empty slot, merged into the same item (the
// remainder stays held), else swapped. Equipment slots accept only a single item of the matching kind.
void OwInvPick(OwInv *v);
// Puts a still-held stack back (first slots that take it; blocks that find no room are lost).
void OwInvReturnHeld(OwInv *v);
// Ticket 039: a lone L / R release while the screen is open flips `page` (the held stack is returned first).
void OwInvPageFlip(OwInv *v);
// Clamp after a list shrinks, then wrap one row in either direction.
int OwListMove(int cursor, int dy, int count);
// Ticket 039: Up / Down on the crafting page move `rcursor`, wrapping over the recipe count.
void OwInvStationMove(OwInv *v, int dx);
void OwInvRecipeMove(OwInv *v, int dy);
// Ticket 039: Y on the crafting page crafts the recipe at `rcursor` (see OwCraft).
void OwInvCraftPick(OwInv *v, uint8_t stations);

#endif
