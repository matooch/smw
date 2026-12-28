#ifndef OW_MAP_H
#define OW_MAP_H

#include "ow_players.h"
#include <stdint.h>
#include <stdbool.h>

// Each page covers 1024 tiles across and all 512 rows. Slots 0 and 1
// permanently cover [-1024,1023] around spawn. Other pages recycle FIFO.
enum { kMapPages = 128, kMapTowns = 128 };
typedef struct {
  int32_t page[kMapPages];
  uint16_t bits[kMapPages][32];
  uint32_t next;
  int32_t town_x[kMapTowns], town_y[kMapTowns];
  uint32_t towns;
  int32_t pin_x[kOwPlayers], pin_y[kOwPlayers];  // Row plus one, zero means absent.
} OwExplored;

// The cursor determines the next pin, so replay needs it too.
typedef struct {
  int32_t x, y;
  uint8_t zoom, open;
  int8_t drag_x, drag_y;  // Pixels short of the next tile at the current zoom.
} OwMapCursor;

typedef struct {
  OwExplored explored;
  OwMapCursor cursor[kOwPlayers];
} OwMap;

static inline int OwMapPage(const OwExplored *e, int page) {
  if (page == -1 || page == 0) return page + 1;
  for (int i = 2; i < kMapPages; i++)
    if (e->page[i] == page) return i;
  return -1;
}

static inline bool OwMapSeen(const OwExplored *e, int cx, int cy) {
  int i = OwMapPage(e, cx >> 5);
  return i >= 0 && (unsigned)cy < 16 && (e->bits[i][cx & 31] & (1u << cy));
}

static inline void OwMapReveal(OwExplored *e, int cx, int cy) {
  if ((unsigned)cy >= 16) return;
  int i = OwMapPage(e, cx >> 5);
  if (i < 0) {
    i = 2 + e->next;
    e->next = (e->next + 1) % (kMapPages - 2);
    e->page[i] = cx >> 5;
    for (int j = 0; j < 32; j++) e->bits[i][j] = 0;
  }
  e->bits[i][cx & 31] |= 1u << cy;
}
#endif
