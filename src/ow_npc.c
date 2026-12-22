#include "ow_npc.h"
#include "ow_clock.h"
#include "ow_rng.h"
#include "ow_village.h"
#include "ow_world.h"
#include <stdlib.h>
#include <string.h>

// A 512-column window cannot span two sites (600 apart, at most 80 wide).
// Probe both edges and sample more often than the shortest village (41).
static OwVillage FindTown(uint64_t seed, int x0) {
  for (int i = 0; i < kOwWindowW; i += 32) {
    OwVillage v = OwVillageAt(seed, x0 + i);
    if (v.count) return v;
  }
  return OwVillageAt(seed, x0 + kOwWindowW - 1);
}

// Each percent of the day starts at the preceding destination. Walk at
// half a pixel per tick, then rest. Even the longest trip (160 px) fits
// in 360 ticks. Re-entry, save reload and overlapping zones thus agree.
static int Destination(const OwNpc *a, int phase, int door) {
  if (phase == 0 || phase >= 60) return door;
  int centre = 1 + a->home * kOwHousePitch + kOwHousePitch / 2;
  return centre * 16 + (int)(OwHash3(a->id, phase, 111) % 161) - 80;
}

void OwNpcStep(OwTown *town, uint64_t seed, int x0, int y0, uint32_t clock) {
  memset(town, 0, sizeof(*town));
  bool cave = y0 + kOwWindowH > 200;
  OwVillage v = cave ? OwNearestOutpost(seed, x0 + kOwWindowW / 2) : FindTown(seed, x0);
  if (v.right < x0 || v.left >= x0 + kOwWindowW) return;
  if (!v.count || v.floor < y0 || v.floor - 2 >= y0 + kOwWindowH) return;
  town->left = v.left;
  town->floor = v.floor;
  town->count = cave ? 1 : v.count > 5 ? 5 : v.count;
  int phase = OwDayPhase(clock);
  int travel = (clock % (kOwDayFrames / 100)) / 2;
  for (int i = 0; i < town->count; i++) {
    OwNpc *a = &town->actors[i];
    a->id = OwHash3(seed + 111, v.left, i);
    if (cave) a->id = kOwCaveTrader;
    else if (a->id == kOwCaveTrader) a->id--;
    a->home = i;
    a->role = i % kNpcRoles;
    int door = (v.houses[i].left - v.left) * 16;
    // Cave traders patrol the first hut continuously, including midnight.
    int from = cave ? door + (phase & 1 ? 80 : 0) : Destination(a, phase, door);
    int to = cave ? door + (phase & 1 ? 0 : 80) : Destination(a, phase + 1, door);
    a->facing_left = to < from;
    if (travel < abs(to - from)) {
      a->x = from + (a->facing_left ? -travel : travel);
      a->state = !cave && phase == 59 ? kNpcGoHome : kNpcWalk;
    } else {
      a->x = to;
      a->state = !cave && phase >= 59 ? kNpcInside : kNpcIdle;
    }
  }
}

const OwNpc *OwNpcTalkTarget(const OwTown *town, int x0, int y0, int x, int feet) {
  const OwNpc *target = NULL;
  int best = 17;
  if (!town->count || abs((town->floor - y0) * 16 - feet) > 16) return NULL;
  for (int i = 0; i < town->count; i++) {
    const OwNpc *a = &town->actors[i];
    int distance = abs((town->left - x0) * 16 + a->x + 8 - x);
    // Indoor residents answer at their door.
    if (distance < best) {
      best = distance;
      target = a;
    }
  }
  return target;
}
