#ifndef OW_STORE_H
#define OW_STORE_H

// Stored world edits (ticket 020): the tiles that differ from generation, sorted by (x, y). Pure: no game headers.
// Ticket 102: generation is generator v2 (OwGenTile) and the window is 27 rows at world row y0.
#include <stdint.h>
#include <stdbool.h>
#include "ow_world.h"

enum { kOwMaxEdits = 16384 };

// x is a world column, y a world row (0..511, ticket 102), tile an OwTile. Explicit pad: no padding bytes in the hash.
typedef struct OwEdit { uint16_t x; uint16_t y; uint8_t tile; uint8_t pad; } OwEdit;
typedef struct OwWorldEdits { uint32_t count; OwEdit e[kOwMaxEdits]; } OwWorldEdits;

bool OwStoreSet(OwWorldEdits *s, int x, int y, uint8_t tile);  // Insert or replace; false (unchanged) when full.
bool OwStoreFind(const OwWorldEdits *s, int x, int y, uint8_t *tile);
void OwStoreRange(const OwWorldEdits *s, int x0, int x1, uint32_t *lo, uint32_t *hi);  // Entries with x0 <= x < x1.
// Replaces the stored edits inside the window (columns x0..x0+kOwWindowW-1, rows y0..y0+kOwWindowH-1) by the diff of
// win against generation; edits outside it stay. False, store unchanged, if the result would exceed kOwMaxEdits.
bool OwStoreFlush(OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW]);
// Window at (x0, y0) = generation with the stored edits of that area applied.
void OwStoreLoad(const OwWorldEdits *s, uint64_t seed, int x0, int y0, uint8_t win[kOwWindowH][kOwWindowW]);
// Entries the store would hold after OwStoreFlush(win).
uint32_t OwStoreCountAfterFlush(const OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW]);
// Ticket 102: the world tile at (x, y): the stored edit if there is one, else generation (OwGenTile).
uint8_t OwWorldTile(const OwWorldEdits *s, uint64_t seed, int x, int y);

#endif
