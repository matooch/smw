#ifndef OW_NOBUILD_H
#define OW_NOBUILD_H

#include <stdbool.h>
#include <string.h>
#include "ow_world.h"

// Sparse rows of 32 cells. Sorted by (y, x), with empty words removed and
// unused slots zero so the rollback hash is independent of insertion order.
enum { kOwMaskWords = 1024 };
typedef struct OwMaskWord { int32_t x, y; uint32_t bits; } OwMaskWord;
typedef struct OwNoBuild {
  uint32_t count;
  OwMaskWord words[kOwMaskWords];
} OwNoBuild;

static inline uint32_t OwMaskIndex(const OwNoBuild *m, int x, int y) {
  uint32_t lo = 0, hi = m->count;
  while (lo < hi) {
    uint32_t mid = (lo + hi) / 2;
    const OwMaskWord *w = &m->words[mid];
    if (w->y < y || (w->y == y && w->x < x))
      lo = mid + 1;
    else
      hi = mid;
  }
  return lo;
}

static inline bool OwMaskHas(const OwNoBuild *m, int x, int y) {
  uint32_t i = OwMaskIndex(m, x & ~31, y);
  return i < m->count && m->words[i].x == (x & ~31) && m->words[i].y == y &&
         (m->words[i].bits & (1u << (x & 31)));
}

static inline bool OwMaskSet(OwNoBuild *m, int x, int y, bool on) {
  if ((unsigned)y >= kOwWorldRows) return false;
  uint32_t bit = 1u << (x & 31);
  x &= ~31;
  uint32_t i = OwMaskIndex(m, x, y);
  OwMaskWord *w = m->words + i;
  if (i == m->count || w->x != x || w->y != y) {
    if (!on) return true;
    if (m->count == kOwMaskWords) return false;
    memmove(w + 1, w, (m->count - i) * sizeof(*w));
    *w = (OwMaskWord){x, y, bit};
    m->count++;
  } else if (on) {
    w->bits |= bit;
  } else if (!(w->bits &= ~bit)) {
    memmove(w, w + 1, (m->count - i - 1) * sizeof(*w));
    m->words[--m->count] = (OwMaskWord){0};
  }
  return true;
}
#endif
