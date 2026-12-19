#ifndef OW_INV_H
#define OW_INV_H

// Open-world inventory (ticket 015). Pure: no game headers, unit-tested in tests/ow_inv_test.c.
// 32 slots per player: 0-7 hotbar, 8-31 bag. Item ids are OwTile ids (0 = empty).
#include <stdint.h>
#include <stdbool.h>

enum { kOwHotbar = 8, kOwSlots = 32, kOwMaxStack = 99, kOwChordFrames = 4 };
enum { kOwBtnL = 1, kOwBtnR = 2 };

// All uint8, no padding: saved and hashed as raw bytes.
typedef struct OwInv {
  uint8_t item[kOwSlots];
  uint8_t count[kOwSlots];
  uint8_t selected;    // Hotbar index 0-7.
  uint8_t open;        // Inventory-open flag.
  uint8_t prev;        // L/R held last frame (kOwBtn*).
  uint8_t age[2];      // Frames since L / R went down (saturating).
  uint8_t chorded;     // This L/R gesture was a chord: releases move nothing.
} OwInv;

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

#endif
