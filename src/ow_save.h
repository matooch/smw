#ifndef OW_SAVE_H
#define OW_SAVE_H

// Open-world save file bytes (ticket 022; version 2 in ticket 029). Pure: no game headers, unit-tested in tests/ow_save_test.c.
// Little-endian: "SMWOW", version 2, seed u64, window_x0 u16, xpos u16, ypos u16,
// 4 x (item[32], count[32], selected, equip, hp), edit count u32, edits (x u16, y u8, tile u8),
// FNV-1a 32 of everything before it. A version 1 file (no equip/hp) still parses: equip 0, hp full.
#include <stdint.h>
#include <stddef.h>
#include "ow_inv.h"
#include "ow_store.h"

typedef struct OwSaveData {
  uint64_t seed;
  uint16_t window_x0;
  uint16_t xpos, ypos;  // Player 1, in the window.
  OwInv inv[4];         // Only item, count, selected and equip are saved; the rest loads as zero.
  uint8_t hp[4];        // Current HP per player (ticket 029); armor is not saved.
  OwWorldEdits edits;
} OwSaveData;

enum { kOwSaveVersion = 2, kOwSaveMax = 5 + 1 + 8 + 6 + 4 * 67 + 4 + kOwMaxEdits * 4 + 4 };

// Writes the file bytes; returns their count, or 0 if cap is too small.
size_t OwSaveSerialise(const OwSaveData *d, uint8_t *out, size_t cap);
// NULL and *out filled if the bytes are a valid save for `seed`; else a reason (out is then undefined).
const char *OwSaveParse(const uint8_t *in, size_t n, uint64_t seed, OwSaveData *out);

#endif
