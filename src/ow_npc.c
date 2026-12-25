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
static int Destination(const OwNpc *a, const OwPersona *p, int phase, int bed, int centre, int min, int max) {
  if (phase == 0 || phase >= bed) return a->door;
  int to = centre + (phase % 4 < 2 ? p->place : (int)(OwHash3(a->id, phase, 111) % 161) - 80);  // Now and then back to where they like it best.
  return to < min ? min : to > max ? max : to;
}

// Half of the time where they work, else by their door: so no trip is longer than the others'.
static int Workday(const OwNpc *a, int phase, int bed, int work, int min, int max) {
  if (phase == 0 || phase >= bed) return a->door;
  int to = phase % 4 < 2 ? work : a->door + (int)(OwHash3(a->id, phase, 191) % 33) - 16;
  return to < min ? min : to > max ? max : to;
}

// Out from dusk to dawn: to one end of their walk, home, and to the other. In between a guard sleeps.
enum { kGuardUp = 50, kGuardDown = 4 };
static int Patrol(const OwNpc *a, int phase, int min, int max) {
  if ((phase >= kGuardDown && phase < kGuardUp) || !(phase & 1)) return a->door;
  return phase & 2 ? max : min;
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

static int Far(int left, int right, int x) { return x < left ? left - x : x > right ? x - right : 0; }

void OwNpcStep(OwTown *town, OwFolks *folks, const OwTowns *towns, uint64_t seed, int x0, int y0, int near, uint32_t clock, const OwJobs *jobs,
               const OwSettle *settle) {
  memset(town, 0, sizeof(*town));
  bool cave = y0 + kOwWindowH > 200;
  OwVillage v = cave ? OwNearestOutpost(seed, x0 + kOwWindowW / 2) : FindTown(seed, x0);
  if (v.right < x0 || v.left >= x0 + kOwWindowW) v.count = 0;
  const OwTownSite *site = NULL;
  for (uint32_t i = 0; !cave && i < towns->count; i++) {
    OwVillage t = OwSettlementAt(towns, seed, towns->site[i].x);
    if (!t.count || t.right < x0 || t.left >= x0 + kOwWindowW || (v.count && Far(v.left, v.right, near) <= Far(t.left, t.right, near))) continue;
    v = t;
    site = &towns->site[i];
  }
  if (!v.count || v.floor < y0 || v.floor - 2 >= y0 + kOwWindowH) return;
  town->left = v.left;
  town->right = v.right;
  town->floor = v.floor;
  town->count = cave ? 1 : v.count > 5 ? 5 : v.count;
  if (site)
    for (int i = town->count = 0; i < kTownHomes; i++)
      if (site->home[i].state == kHomeLived) town->count = i + 1;
  int rank = 0;
  // Ticket 237: in a world that fills up, who of a generated village is there.
  bool first = settle && settle->here && v.left == settle->left;
  unsigned lived = ~0u;
  if (settle && settle->here && !site && !cave)
    lived = first ? settle->here : OwSettleDistant(seed, v.left, town->count, abs(v.left - settle->left));
  int phase = OwDayPhase(clock);
  int travel = (clock % (kOwDayFrames / 100)) / 2;
  for (int i = 0; i < town->count; i++) {
    OwNpc *a = &town->actors[i];
    const OwResident *r = site ? &site->home[i] : NULL;
    a->home = i;
    if (r && r->state != kHomeLived) {
      a->state = kNpcGone;
      continue;
    }
    if (!(lived >> i & 1)) {
      *a = (OwNpc){.home = i, .state = kNpcGone, .floor = v.floor, .door = (v.houses[i].left - v.left) * 16};
      continue;
    }
    OwFolk *f = OwFolkFind(folks, v.left, i);
    if (f && !site && !OwHauntHome(&towns->haunts, v.left, i)) OwFolkSettle(f, clock);
    int gen = f ? f->gen : 0;
    OwPersona p;
    a->id = a->who = OwWhoLives(towns, seed, v.left, i, town->count, gen, &p);
    a->persona = p;
    if (cave) a->id = kOwCaveTrader;
    else if (a->id == kOwCaveTrader) a->who = --a->id;
    int graves = f ? gen - f->away + (f->died != 0) : 0;
    a->graves = graves > 255 ? 255 : graves;
    a->role = first && !site ? OwSettleRole(settle, i) : i % kNpcRoles;
    if (site) {  // The first homes get the trades that a town of this size has.
      a->role = f && f->died ? kNpcGuide : rank == 0 && site->level >= 2 ? kNpcTrader : rank == 1 && site->level >= 3 ? kNpcSmith : kNpcGuide;
      rank += !(f && f->died);
    }
    a->door = ((r ? r->door_x : v.houses[i].left) - v.left) * 16;
    a->floor = r ? r->floor : v.floor;
    const OwJob *job = r && jobs && !(f && f->died) ? OwJobOf(jobs, v.left, i) : NULL;
    int stroll = job ? kTownWalk : 5;
    int min = r ? a->door + 16 * (r->west < -stroll ? -stroll : r->west) : 0, max = r ? a->door + 16 * (r->east > stroll ? stroll : r->east) : (v.right - v.left) * 16;
    int centre = r ? a->door : (1 + i * kOwHousePitch + kOwHousePitch / 2) * 16;
    int bed = OwHasTrait(&p, kTraitNightOwl) ? 80 : 60;
    // Cave traders patrol the first hut continuously, including midnight.
    int from = cave ? a->door + (phase & 1 ? 80 : 0) : Destination(a, &p, phase, bed, centre, min, max);
    int to = cave ? a->door + (phase & 1 ? 0 : 80) : Destination(a, &p, phase + 1, bed, centre, min, max);
    bool guard = job && job->job == kJobGuard, inside = guard ? phase >= kGuardDown && phase < kGuardUp - 1 : !cave && phase >= bed - 1;
    if (guard) p.fights = a->persona.fights = 1, from = Patrol(a, phase, min, max), to = Patrol(a, phase + 1, min, max);
    else if (job) from = Workday(a, phase, bed, (job->at - v.left) * 16, min, max), to = Workday(a, phase + 1, bed, (job->at - v.left) * 16, min, max);
    a->facing_left = to < from;
    if (travel < abs(to - from)) {
      a->x = from + (a->facing_left ? -travel : travel);
      a->state = !cave && !guard && phase == bed - 1 ? kNpcGoHome : kNpcWalk;
    } else {
      a->x = to;
      a->state = inside ? kNpcInside : kNpcIdle;
    }
    if (job && !guard && !job->stop && a->state == kNpcIdle && phase && phase < bed - 1 && phase % 4 < 2) {  // The work itself is in OwJobsStep.
      a->state = clock % 48 < 24 ? kNpcRaise : clock % 48 < 32 ? kNpcStrike : kNpcIdle;
      a->facing_left = (job->at - v.left) * 16 < a->x;
    }
    a->hp_max = OwFolkMaxHp(&p);
    if (f && f->used) {
      OwFolkMove(f, &p, a->x, a->state == kNpcInside, a->door, min, max, clock);
      Overlay(a, f, clock);
    }
    if (r && r->bad && !a->emote && a->state != kNpcGone) a->emote = kEmoteSad;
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
  for (int i = 0; i < town->count; i++) {
    const OwNpc *a = &town->actors[i];
    if (abs((a->floor - y0) * 16 - feet) > 16) continue;
    int distance = abs((town->left - x0) * 16 + a->x + 8 - x);
    // Indoor residents answer at their door.
    if (distance < best && a->state != kNpcGone) {
      best = distance;
      target = a;
    }
  }
  return target;
}
