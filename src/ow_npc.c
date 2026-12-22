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
static int Destination(const OwNpc *a, const OwPersona *p, int phase, int bed) {
  if (phase == 0 || phase >= bed) return a->door;
  int centre = (1 + a->home * kOwHousePitch + kOwHousePitch / 2) * 16;
  if (phase % 4 < 2) return centre + p->place;  // Back to where they like it best.
  return centre + (int)(OwHash3(a->id, phase, 111) % 161) - 80;
}

// A record says where they really are: off their walk, hurt or gone.
static void Overlay(OwNpc *a, const OwFolk *f, uint32_t clock) {
  if (f->died) {
    a->state = kNpcGone;
    a->x = a->door;
    return;
  }
  a->emote = f->emote;
  if (f->mode != kFolkCalm) {
    a->x = f->x;
    a->facing_left = f->facing_left;
    a->state = f->mode == kFolkFlee ? f->x == a->door ? kNpcInside : kNpcScared : f->mode == kFolkDodge ? kNpcScared :
               f->swing > kFolkStrike ? kNpcRaise : f->swing ? kNpcStrike :
               f->moved ? kNpcWalk : kNpcIdle;
  }
  if (f->wound && clock - f->hurt < 16) a->state = kNpcHurt;
}

void OwNpcStep(OwTown *town, OwFolks *folks, uint64_t seed, int x0, int y0, uint32_t clock) {
  memset(town, 0, sizeof(*town));
  bool cave = y0 + kOwWindowH > 200;
  OwVillage v = cave ? OwNearestOutpost(seed, x0 + kOwWindowW / 2) : FindTown(seed, x0);
  if (v.right < x0 || v.left >= x0 + kOwWindowW) return;
  if (!v.count || v.floor < y0 || v.floor - 2 >= y0 + kOwWindowH) return;
  town->left = v.left;
  town->right = v.right;
  town->floor = v.floor;
  town->count = cave ? 1 : v.count > 5 ? 5 : v.count;
  int phase = OwDayPhase(clock);
  int travel = (clock % (kOwDayFrames / 100)) / 2;
  for (int i = 0; i < town->count; i++) {
    OwNpc *a = &town->actors[i];
    OwFolk *f = OwFolkFind(folks, v.left, i);
    if (f) OwFolkSettle(f, clock);
    int gen = f ? f->gen : 0;
    a->id = a->who = OwHash3(seed + 111, v.left, i + 8 * gen);
    if (cave) a->id = kOwCaveTrader;
    else if (a->id == kOwCaveTrader) a->who = --a->id;
    a->home = i;
    a->role = i % kNpcRoles;
    a->graves = f ? (gen > 255 ? 255 : gen) + (f->died && gen < 255) : 0;
    a->door = (v.houses[i].left - v.left) * 16;
    OwPersona p = OwPersonaOf(seed, v.left, i, town->count, gen);
    int bed = OwHasTrait(&p, kTraitNightOwl) ? 80 : 60;
    // Cave traders patrol the first hut continuously, including midnight.
    int from = cave ? a->door + (phase & 1 ? 80 : 0) : Destination(a, &p, phase, bed);
    int to = cave ? a->door + (phase & 1 ? 0 : 80) : Destination(a, &p, phase + 1, bed);
    a->facing_left = to < from;
    if (travel < abs(to - from)) {
      a->x = from + (a->facing_left ? -travel : travel);
      a->state = !cave && phase == bed - 1 ? kNpcGoHome : kNpcWalk;
    } else {
      a->x = to;
      a->state = !cave && phase >= bed - 1 ? kNpcInside : kNpcIdle;
    }
    a->hp_max = OwFolkMaxHp(&p);
    if (f && f->used) {
      OwFolkMove(f, &p, a->x, a->state == kNpcInside, a->door, (v.right - v.left) * 16, clock);
      Overlay(a, f, clock);
    }
    a->hp = OwFolkHp(f, &p, clock);
  }
}

const OwNpc *OwTownFind(const OwTown *town, uint32_t id) {
  for (int i = 0; i < town->count; i++)
    if (town->actors[i].id == id && town->actors[i].state != kNpcGone) return &town->actors[i];
  return NULL;
}

const OwNpc *OwNpcTalkTarget(const OwTown *town, int x0, int y0, int x, int feet) {
  const OwNpc *target = NULL;
  int best = 17;
  if (!town->count || abs((town->floor - y0) * 16 - feet) > 16) return NULL;
  for (int i = 0; i < town->count; i++) {
    const OwNpc *a = &town->actors[i];
    int distance = abs((town->left - x0) * 16 + a->x + 8 - x);
    // Indoor residents answer at their door.
    if (distance < best && a->state != kNpcGone) {
      best = distance;
      target = a;
    }
  }
  return target;
}
