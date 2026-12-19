#include <string.h>
#include "ow_store.h"

static uint32_t Lower(const OwWorldEdits *s, int x, int y) {  // First index with key >= (x, y).
  uint32_t lo = 0, hi = s->count, key = (uint32_t)x << 8 | (uint32_t)y;
  while (lo < hi) {
    uint32_t m = (lo + hi) / 2;
    if (((uint32_t)s->e[m].x << 8 | s->e[m].y) < key)
      lo = m + 1;
    else
      hi = m;
  }
  return lo;
}

bool OwStoreSet(OwWorldEdits *s, int x, int y, uint8_t tile) {
  uint32_t i = Lower(s, x, y);
  if (i < s->count && s->e[i].x == x && s->e[i].y == y) {
    s->e[i].tile = tile;
    return true;
  }
  if (s->count >= kOwMaxEdits)
    return false;
  memmove(&s->e[i + 1], &s->e[i], (s->count - i) * sizeof(OwEdit));
  s->e[i] = (OwEdit){ (uint16_t)x, (uint8_t)y, tile };
  s->count++;
  return true;
}

bool OwStoreFind(const OwWorldEdits *s, int x, int y, uint8_t *tile) {
  uint32_t i = Lower(s, x, y);
  if (i >= s->count || s->e[i].x != x || s->e[i].y != y)
    return false;
  *tile = s->e[i].tile;
  return true;
}

void OwStoreRange(const OwWorldEdits *s, int x0, int x1, uint32_t *lo, uint32_t *hi) {
  *lo = Lower(s, x0, 0);
  *hi = Lower(s, x1, 0);
}

// Writes the window tiles that differ from generation, in (x, y) order, to out (if not NULL); returns how many.
static uint32_t Diff(uint64_t seed, int x0, const uint8_t win[kOwWindowH][kOwWindowW], OwEdit *out) {
  static uint8_t gen[kOwWindowH][kOwWindowW];
  uint32_t n = 0;
  OwGenColumns(seed, x0, kOwWindowW, gen);
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++)
      if (win[y][x] != gen[y][x]) {
        if (out)
          out[n] = (OwEdit){ (uint16_t)(x0 + x), (uint8_t)y, win[y][x] };
        n++;
      }
  return n;
}

uint32_t OwStoreCountAfterFlush(const OwWorldEdits *s, uint64_t seed, int x0, const uint8_t win[kOwWindowH][kOwWindowW]) {
  uint32_t lo, hi;
  OwStoreRange(s, x0, x0 + kOwWindowW, &lo, &hi);
  return s->count - (hi - lo) + Diff(seed, x0, win, 0);
}

bool OwStoreFlush(OwWorldEdits *s, uint64_t seed, int x0, const uint8_t win[kOwWindowH][kOwWindowW]) {
  static OwEdit mine[kOwWindowH * kOwWindowW];
  uint32_t lo, hi, n = Diff(seed, x0, win, mine);
  OwStoreRange(s, x0, x0 + kOwWindowW, &lo, &hi);
  if (s->count - (hi - lo) + n > kOwMaxEdits)
    return false;
  memmove(&s->e[lo + n], &s->e[hi], (s->count - hi) * sizeof(OwEdit));
  memcpy(&s->e[lo], mine, n * sizeof(OwEdit));
  s->count = s->count - (hi - lo) + n;
  return true;
}

void OwStoreLoad(const OwWorldEdits *s, uint64_t seed, int x0, uint8_t win[kOwWindowH][kOwWindowW]) {
  uint32_t lo, hi;
  OwGenColumns(seed, x0, kOwWindowW, win);
  OwStoreRange(s, x0, x0 + kOwWindowW, &lo, &hi);
  for (uint32_t i = lo; i < hi; i++)
    win[s->e[i].y][s->e[i].x - x0] = s->e[i].tile;
}
