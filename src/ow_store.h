#ifndef OW_STORE_H
#define OW_STORE_H

// Stored world edits (tickets 020, 107): the tiles that differ from generation, kept sparse per 32x32 chunk in a hash
// map, for an unbounded world (x, y are int32 columns and rows). Pure: no game headers.
//
// Rollback (107): the store is NOT in a rollback snapshot. Every change a simulated frame makes is appended to a journal
// (x, y, old, new); a snapshot only holds the journal position (OwStoreHead), and OwStoreSeek moves the store to
// any position inside the journal by undoing or redoing entries. A running hash makes OwStoreHash O(1).
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "ow_world.h"

enum {
  kOwNoEdit = 0xFF,       // A cell without a stored edit (= generation).
  kOwStoreChunk = 32,     // Chunk side: the generator's chunk (kOwChunk).
  kOwRegionChunks = 8,    // Save region side in chunks: 256 x 256 tiles.
  kOwRegionTiles = 256,
  kOwJournalN = 1 << 17   // Journal entries kept (a ring); far more than the rollback ring (128 frames) ever adds.
};

// x, y world column and row, tile an OwTile / OwMat id.
typedef struct OwEdit { int32_t x, y; uint8_t tile, pad[3]; } OwEdit;
typedef struct OwChunkEdits { int32_t cx, cy; uint32_t count; uint8_t dirty; uint8_t t[kOwStoreChunk * kOwStoreChunk]; } OwChunkEdits;
typedef struct OwJournalEntry { int32_t x, y; uint8_t old_tile, new_tile, pad[2]; } OwJournalEntry;
// Zero-initialised is a valid empty store (memory is allocated on the first edit).
typedef struct OwWorldEdits {
  OwChunkEdits **slot;       // Open-addressing table of chunks, never shrinks.
  uint32_t cap, chunks;
  uint64_t count, hash;      // Edits stored; running hash: the wrapping sum of a mixed hash of each (x, y, tile).
  OwJournalEntry *journal;   // Ring of kOwJournalN, indexed by seq & (kOwJournalN - 1).
  uint32_t head, top;        // The current position, and one past the newest entry (top > head after an undo).
} OwWorldEdits;

bool OwStoreFind(const OwWorldEdits *s, int x, int y, uint8_t *tile);
// Sets the edit at (x, y), tile kOwNoEdit removes it; journalled. Does nothing if it already holds that.
void OwStoreSet(OwWorldEdits *s, int x, int y, uint8_t tile);
// A change from a saved world: like OwStoreSet but not journalled and not marked dirty (the file already has it).
void OwStoreLoadEdit(OwWorldEdits *s, int x, int y, uint8_t tile);
uint64_t OwStoreHash(const OwWorldEdits *s);  // O(1): folds count and the running hash.
uint32_t OwStoreHead(const OwWorldEdits *s);
// Moves the store to journal position `pos`, undoing or redoing entries. False (store unchanged) if pos is outside the
// journal (older than the ring keeps, or newer than the newest entry).
bool OwStoreSeek(OwWorldEdits *s, uint32_t pos);

// A pending change of one tile, from the window that is not flushed yet.
typedef struct OwPend { int32_t x, y; uint8_t tile; } OwPend;  // tile kOwNoEdit = back to generation.
enum { kOwMaxPend = kOwWindowH * kOwWindowW };
// The changes the window (columns x0.., rows y0..) holds against the world as the store has it; returns how many (in out).
uint32_t OwStoreDiff(const OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW], OwPend *out);
// Applies OwStoreDiff to the store, journalled.
void OwStoreFlush(OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW]);
// Window at (x0, y0) = generation with the stored edits of that area applied.
void OwStoreLoad(const OwWorldEdits *s, uint64_t seed, int x0, int y0, uint8_t win[kOwWindowH][kOwWindowW]);
// The world tile at (x, y): the stored edit if there is one, else generation (OwGenTile).
uint8_t OwWorldTile(const OwWorldEdits *s, uint64_t seed, int x, int y);

// Ticket 190: the wall behind cell (x, y), an OwItemWall id, or 0. Walls are edits of this store, kOwWorldRows further down,
// where there is no world: so the journal, the hash, the region files and a joiner's bundle hold them too.
uint8_t OwWallAt(const OwWorldEdits *s, int x, int y);
void OwWallSet(OwWorldEdits *s, int x, int y, uint8_t wall);  // Journalled; 0 takes it away.

// Regions (8x8 chunks) for saving. Region (rx, ry) covers x in [rx*256, rx*256+256).
int OwRegionOf(int v);  // v >> 8, floored.
// The regions that changed since they were last cleared, up to cap of them (rx, ry pairs); returns how many.
uint32_t OwStoreDirtyRegions(const OwWorldEdits *s, int32_t (*out)[2], uint32_t cap);
void OwStoreClearDirty(OwWorldEdits *s, int rx, int ry);
// The edits of a region as the store holds them with pend applied on top, sorted by (x, y); out holds up to 65536.
uint32_t OwStoreRegionEdits(const OwWorldEdits *s, const OwPend *pend, uint32_t npend, int rx, int ry, OwEdit *out);
void OwStoreFree(OwWorldEdits *s);
// Ticket 248: the whole store at its current position, and the cells the journal changed since `from`, for a machine that
// joins. OwStorePack returns the size, and writes when out is not NULL. OwStoreUnpack replaces the store; false: bad bytes.
size_t OwStorePack(const OwWorldEdits *s, uint32_t from, uint8_t *out);
bool OwStoreUnpack(OwWorldEdits *s, const uint8_t *p, size_t n);

#endif
