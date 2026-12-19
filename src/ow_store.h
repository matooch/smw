#ifndef OW_STORE_H
#define OW_STORE_H

// Stored world edits (ticket 020): the tiles that differ from generation, sorted by (x, y). Pure: no game headers.
#include <stdint.h>
#include <stdbool.h>
#include "ow_world.h"

enum { kOwMaxEdits = 16384 };

typedef struct OwEdit { uint16_t x; uint8_t y; uint8_t tile; } OwEdit;  // x is a world column, tile an OwTile.
typedef struct OwWorldEdits { uint32_t count; OwEdit e[kOwMaxEdits]; } OwWorldEdits;

bool OwStoreSet(OwWorldEdits *s, int x, int y, uint8_t tile);  // Insert or replace; false (unchanged) when full.
bool OwStoreFind(const OwWorldEdits *s, int x, int y, uint8_t *tile);
void OwStoreRange(const OwWorldEdits *s, int x0, int x1, uint32_t *lo, uint32_t *hi);  // Entries with x0 <= x < x1.
// Replaces the stored edits for columns x0..x0+kOwWindowW-1 by the diff of win (those columns) against generation.
// False, store unchanged, if the result would exceed kOwMaxEdits.
bool OwStoreFlush(OwWorldEdits *s, uint64_t seed, int x0, const uint8_t win[kOwWindowH][kOwWindowW]);
// Window x0.. = generation with the stored edits of those columns applied.
void OwStoreLoad(const OwWorldEdits *s, uint64_t seed, int x0, uint8_t win[kOwWindowH][kOwWindowW]);
// Entries the store would hold after OwStoreFlush(win).
uint32_t OwStoreCountAfterFlush(const OwWorldEdits *s, uint64_t seed, int x0, const uint8_t win[kOwWindowH][kOwWindowW]);

#endif
