#ifndef OW_USE_H
#define OW_USE_H

#include <stdbool.h>

// World tile rectangles, top left first. Never stored in the world.
enum { kUseNone, kUseDoor, kUseStation, kUseChest, kUseBed, kUseBanner, kUsePipe, kUseWell,
       kUsePlan, kUseYoshi, kUseNest, kUseFort, kUseTravel, kUseReturn, kUseTalk, kUseLandmark };
typedef struct {
  int kind, x, y, w, h, index;
  bool locked;
} OwUse;

typedef struct {
  int x, feet, tx, ty;  // Player in pixels, selector in tiles.
  bool right, pointer;
  OwUse best;
  int rank, distance;
} OwSearch;

static inline void OwConsider(OwSearch *s, OwUse u) {
  bool hit = (unsigned)(s->tx - u.x) < u.w && (unsigned)(s->ty - u.y) < u.h;
  if (s->pointer && !hit) return;
  int dx = u.x * 16 + u.w * 8 - s->x, dy = (u.y + u.h) * 16 - s->feet;
  int rank = hit ? 2 : (s->right ? dx > 0 : dx < 0);
  int distance = dx * dx + dy * dy;
  if (!s->best.kind || rank > s->rank || (rank == s->rank && distance < s->distance))
    s->best = u, s->rank = rank, s->distance = distance;
}

int OwActiveStationMask(int slot);
OwUse OwUseTarget(int slot);
void OwFortTargets(int slot, OwSearch *s);
#endif
