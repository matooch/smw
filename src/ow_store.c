#include <string.h>
#include "ow_store.h"

static uint32_t Key(const OwEdit *e) { return (uint32_t)e->x << 16 | e->y; }

static uint32_t Lower(const OwWorldEdits *s, int x, int y) {  // First index with key >= (x, y).
  uint32_t lo = 0, hi = s->count, key = (uint32_t)x << 16 | (uint32_t)y;
  while (lo < hi) {
    uint32_t m = (lo + hi) / 2;
    if (Key(&s->e[m]) < key)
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
  s->e[i] = (OwEdit){ (uint16_t)x, (uint16_t)y, tile, 0 };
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

static bool InWindow(const OwEdit *e, int x0, int y0) {
  return e->x >= x0 && e->x < x0 + kOwWindowW && e->y >= y0 && e->y < y0 + kOwWindowH;
}

// Writes the window tiles that differ from generation, in (x, y) order, to out (if not NULL); returns how many.
static uint32_t Diff(uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW], OwEdit *out) {
  static uint8_t gen[kOwWindowH][kOwWindowW];
  uint32_t n = 0;
  OwGenWindowAt(seed, x0, y0, gen);
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++)
      if (win[y][x] != gen[y][x]) {
        if (out)
          out[n] = (OwEdit){ (uint16_t)(x0 + x), (uint16_t)(y0 + y), win[y][x], 0 };
        n++;
      }
  return n;
}

static uint32_t Outside(const OwWorldEdits *s, int x0, int y0) {  // Stored edits that are not inside the window.
  uint32_t n = 0;
  for (uint32_t i = 0; i < s->count; i++)
    n += !InWindow(&s->e[i], x0, y0);
  return n;
}

uint32_t OwStoreCountAfterFlush(const OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW]) {
  return Outside(s, x0, y0) + Diff(seed, x0, y0, win, 0);
}

bool OwStoreFlush(OwWorldEdits *s, uint64_t seed, int x0, int y0, const uint8_t win[kOwWindowH][kOwWindowW]) {
  static OwEdit mine[kOwWindowH * kOwWindowW];
  static OwEdit merged[kOwMaxEdits];
  uint32_t n = Diff(seed, x0, y0, win, mine);
  if (Outside(s, x0, y0) + n > kOwMaxEdits)
    return false;
  uint32_t a = 0, b = 0, o = 0;  // Merge the kept edits and the window's, both sorted.
  for (;;) {
    while (a < s->count && InWindow(&s->e[a], x0, y0))
      a++;
    if (a >= s->count && b >= n)
      break;
    merged[o++] = (b >= n || (a < s->count && Key(&s->e[a]) < Key(&mine[b]))) ? s->e[a++] : mine[b++];
  }
  memcpy(s->e, merged, o * sizeof(OwEdit));
  s->count = o;
  return true;
}

void OwStoreLoad(const OwWorldEdits *s, uint64_t seed, int x0, int y0, uint8_t win[kOwWindowH][kOwWindowW]) {
  uint32_t lo, hi;
  OwGenWindowAt(seed, x0, y0, win);
  OwStoreRange(s, x0, x0 + kOwWindowW, &lo, &hi);
  for (uint32_t i = lo; i < hi; i++)
    if (InWindow(&s->e[i], x0, y0))
      win[s->e[i].y - y0][s->e[i].x - x0] = s->e[i].tile;
}

uint8_t OwWorldTile(const OwWorldEdits *s, uint64_t seed, int x, int y) {
  uint8_t t;
  return OwStoreFind(s, x, y, &t) ? t : OwGenTile(seed, x, y);
}
