#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_store.h"
#include "ow_decor.h"

static uint64_t Mix(int x, int y, uint8_t tile) {
  uint64_t h = (uint64_t)(uint32_t)x * 0x9E3779B97F4A7C15ULL ^ ((uint64_t)(uint32_t)y + 1) * 0xC2B2AE3D27D4EB4FULL ^ ((uint64_t)tile + 1) * 0x165667B19E3779F9ULL;
  h ^= h >> 30, h *= 0xBF58476D1CE4E5B9ULL, h ^= h >> 27, h *= 0x94D049BB133111EBULL;
  return h ^ h >> 31;
}

static uint32_t Slot(int cx, int cy, uint32_t cap) { return (uint32_t)(Mix(cx, cy, 0) >> 20) & (cap - 1); }

static OwChunkEdits *FindChunk(const OwWorldEdits *s, int cx, int cy) {
  if (!s->cap)
    return NULL;
  for (uint32_t i = Slot(cx, cy, s->cap);; i = (i + 1) & (s->cap - 1)) {
    OwChunkEdits *c = s->slot[i];
    if (!c || (c->cx == cx && c->cy == cy))
      return c;
  }
}

static void Insert(OwChunkEdits **slot, uint32_t cap, OwChunkEdits *c) {
  uint32_t i = Slot(c->cx, c->cy, cap);
  while (slot[i])
    i = (i + 1) & (cap - 1);
  slot[i] = c;
}

static void Die(void) { fprintf(stderr, "ow store: out of memory\n"), exit(1); }

static OwChunkEdits *MakeChunk(OwWorldEdits *s, int cx, int cy) {
  if (s->chunks * 2 >= s->cap) {  // Grow at half load.
    uint32_t cap = s->cap ? s->cap * 2 : 256;
    OwChunkEdits **slot = calloc(cap, sizeof(*slot));
    if (!slot)
      Die();
    for (uint32_t i = 0; i < s->cap; i++)
      if (s->slot[i])
        Insert(slot, cap, s->slot[i]);
    free(s->slot);
    s->slot = slot, s->cap = cap;
  }
  OwChunkEdits *c = calloc(1, sizeof(*c));
  if (!c)
    Die();
  c->cx = cx, c->cy = cy;
  memset(c->t, kOwNoEdit, sizeof(c->t));
  Insert(s->slot, s->cap, c);
  s->chunks++;
  return c;
}

bool OwStoreFind(const OwWorldEdits *s, int x, int y, uint8_t *tile) {
  const OwChunkEdits *c = FindChunk(s, x >> 5, y >> 5);  // shortcut: >> floors negatives on every target we build for.
  if (!c || c->t[(y & 31) * kOwStoreChunk + (x & 31)] == kOwNoEdit)
    return false;
  *tile = c->t[(y & 31) * kOwStoreChunk + (x & 31)];
  return true;
}

// The one place that changes a cell: keeps count, hash and the dirty flag right.
static bool Put(OwWorldEdits *s, int x, int y, uint8_t tile, bool dirty, uint8_t *old) {
  OwChunkEdits *c = FindChunk(s, x >> 5, y >> 5);
  if (!c && tile == kOwNoEdit)
    return *old = kOwNoEdit, false;
  if (!c)
    c = MakeChunk(s, x >> 5, y >> 5);
  uint8_t *cell = &c->t[(y & 31) * kOwStoreChunk + (x & 31)];
  *old = *cell;
  if (*cell == tile)
    return false;
  if (*cell != kOwNoEdit)
    s->hash -= Mix(x, y, *cell), s->count--, c->count--;
  if (tile != kOwNoEdit)
    s->hash += Mix(x, y, tile), s->count++, c->count++;
  *cell = tile;
  c->dirty |= dirty;
  return true;
}

void OwStoreSet(OwWorldEdits *s, int x, int y, uint8_t tile) {
  uint8_t old;
  if (!Put(s, x, y, tile, true, &old))
    return;
  if (!s->journal && !(s->journal = calloc(kOwJournalN, sizeof(OwJournalEntry))))
    Die();
  s->journal[s->head & (kOwJournalN - 1)] = (OwJournalEntry){ x, y, old, tile, { 0, 0 } };
  s->top = ++s->head;  // A new entry replaces anything that was undone past this point.
}

void OwStoreLoadEdit(OwWorldEdits *s, int x, int y, uint8_t tile) {
  uint8_t old;
  Put(s, x, y, tile, false, &old);
}

uint64_t OwStoreHash(const OwWorldEdits *s) { return s->hash * 0x9E3779B97F4A7C15ULL + s->count; }
uint32_t OwStoreHead(const OwWorldEdits *s) { return s->head; }

bool OwStoreSeek(OwWorldEdits *s, uint32_t pos) {
  uint32_t oldest = s->top > kOwJournalN ? s->top - kOwJournalN : 0;
  if (pos < oldest || pos > s->top)
    return false;
  uint8_t old;
  while (s->head > pos) {
    const OwJournalEntry *e = &s->journal[--s->head & (kOwJournalN - 1)];
    Put(s, e->x, e->y, e->old_tile, true, &old);
  }
  while (s->head < pos) {
    const OwJournalEntry *e = &s->journal[s->head++ & (kOwJournalN - 1)];
    Put(s, e->x, e->y, e->new_tile, true, &old);
  }
  return true;
}

bool OwHasFoliage(const OwWorldEdits *s, uint64_t seed, int x, int y) {
  uint8_t tile;
  if ((unsigned)y >= kOwWorld2H || OwStoreFind(s, x, y, &tile) || OwGenTile(seed, x, y) != kOwAir)
    return false;
  // Cache only the pure generator output. Recheck edits even on a cache hit
  // so a journal seek immediately restores a cut plant.
  static struct {
    uint64_t seed;
    int cx, cy;
    bool valid;
    uint8_t decor[kOwChunk][kOwChunk];
  } cache;
  int cx = x >> 5, cy = y >> 5;
  if (!cache.valid || cache.seed != seed || cache.cx != cx || cache.cy != cy) {
    uint8_t mat[kOwChunk][kOwChunk];
    OwGenChunk(seed, cx, cy, mat);
    OwDecorate(seed, cx, cy, mat, cache.decor);
    cache.seed = seed;
    cache.cx = cx;
    cache.cy = cy;
    cache.valid = true;
  }
  OwDecor kind = OwDecorKind(cache.decor[y & 31][x & 31]);
  return kind == kDecorBush || kind == kDecorPlant;
}

uint8_t OwWorldTile(const OwWorldEdits *s, uint64_t seed, int x, int y) {
  uint8_t t;
  return OwStoreFind(s, x, y, &t) ? t : OwGenTile(seed, x, y);
}

uint32_t OwStoreDiff(const OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW], OwPend *out) {
  static uint8_t gen[kOwWindowH][kOwWindowW];
  uint32_t n = 0;
  OwGenWindowAt(seed, x0, y0, gen);
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++) {
      uint8_t cur;
      if (!OwStoreFind(s, x0 + x, y0 + y, &cur))
        cur = gen[y][x];
      if (win[y][x] != cur)
        out[n++] = (OwPend){ x0 + x, y0 + y, win[y][x] == gen[y][x] ? kOwNoEdit : win[y][x] };
    }
  return n;
}

void OwStoreFlush(OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW]) {
  static OwPend pend[kOwMaxPend];
  uint32_t n = OwStoreDiff(s, seed, x0, y0, win, pend);
  for (uint32_t i = 0; i < n; i++)
    OwStoreSet(s, pend[i].x, pend[i].y, pend[i].tile);
}

void OwStoreLoad(const OwWorldEdits *s, uint64_t seed, int x0, int y0, uint8_t win[kOwWindowH][kOwWindowW]) {
  OwGenWindowAt(seed, x0, y0, win);
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++) {
      uint8_t t;
      if (OwStoreFind(s, x0 + x, y0 + y, &t))
        win[y][x] = t;
    }
}

int OwRegionOf(int v) { return v >> 8; }

uint32_t OwStoreDirtyRegions(const OwWorldEdits *s, int32_t (*out)[2], uint32_t cap) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < s->cap; i++) {
    const OwChunkEdits *c = s->slot[i];
    if (!c || !c->dirty)
      continue;
    int rx = c->cx >> 3, ry = c->cy >> 3;
    uint32_t k = 0;
    while (k < n && !(out[k][0] == rx && out[k][1] == ry))
      k++;
    if (k == n && n < cap)
      out[n][0] = rx, out[n][1] = ry, n++;
  }
  return n;
}

void OwStoreClearDirty(OwWorldEdits *s, int rx, int ry) {
  for (int cy = ry * kOwRegionChunks; cy < (ry + 1) * kOwRegionChunks; cy++)
    for (int cx = rx * kOwRegionChunks; cx < (rx + 1) * kOwRegionChunks; cx++) {
      OwChunkEdits *c = FindChunk(s, cx, cy);
      if (c)
        c->dirty = 0;
    }
}

uint32_t OwStoreRegionEdits(const OwWorldEdits *s, const OwPend *pend, uint32_t npend, int rx, int ry, OwEdit *out) {
  static uint8_t cell[kOwRegionTiles][kOwRegionTiles];  // [x][y]
  int bx = rx * kOwRegionTiles, by = ry * kOwRegionTiles;
  memset(cell, kOwNoEdit, sizeof(cell));
  for (int cy = 0; cy < kOwRegionChunks; cy++)
    for (int cx = 0; cx < kOwRegionChunks; cx++) {
      const OwChunkEdits *c = FindChunk(s, rx * kOwRegionChunks + cx, ry * kOwRegionChunks + cy);
      if (c && c->count)
        for (int y = 0; y < kOwStoreChunk; y++)
          for (int x = 0; x < kOwStoreChunk; x++)
            cell[cx * kOwStoreChunk + x][cy * kOwStoreChunk + y] = c->t[y * kOwStoreChunk + x];
    }
  for (uint32_t i = 0; i < npend; i++)
    if (OwRegionOf(pend[i].x) == rx && OwRegionOf(pend[i].y) == ry)
      cell[pend[i].x - bx][pend[i].y - by] = pend[i].tile;
  uint32_t n = 0;
  for (int x = 0; x < kOwRegionTiles; x++)
    for (int y = 0; y < kOwRegionTiles; y++)
      if (cell[x][y] != kOwNoEdit)
        out[n++] = (OwEdit){ bx + x, by + y, cell[x][y], { 0, 0, 0 } };
  return n;
}

void OwStoreFree(OwWorldEdits *s) {
  for (uint32_t i = 0; i < s->cap; i++)
    free(s->slot[i]);
  free(s->slot);
  free(s->journal);
  memset(s, 0, sizeof(*s));
}
