#include "ow_jobs.h"
#include <stdio.h>
#include <stdlib.h>
#include "ow_items.h"

int OwChestCount(const OwChest *c, int item) {
  int n = 0;
  for (int i = 0; i < kChestSlots; i++) n += c->item[i] == item ? c->count[i] : 0;
  return n;
}

bool OwChestTake(OwChest *c, int item, int n) {
  if (OwChestCount(c, item) < n) return false;
  for (int i = kChestSlots - 1; i >= 0 && n; i--) {
    if (c->item[i] != item) continue;
    int take = c->count[i] < n ? c->count[i] : n;
    n -= take;
    if (!(c->count[i] -= take)) c->item[i] = 0;
  }
  return true;
}

bool OwChestPut(OwChest *c, int item, int n) {
  OwChest next = *c;
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < kChestSlots && n; i++) {
      if (next.item[i] != (pass ? 0 : item)) continue;
      int room = OwItem(item)->max_stack - next.count[i], put = room < n ? room : n;
      if (put <= 0) continue;
      next.item[i] = item, next.count[i] += put, n -= put;
    }
  if (n) return false;
  *c = next;
  return true;
}

const char *OwJobName(int job) {
  static const char *const names[kJobs] = {"NO JOB", "GATHER", "FARM", "CRAFT", "GUARD", "BUILD"};
  return names[job];
}

int OwJobLevel(int job) {
  static const uint8_t levels[kJobs] = {kLevelStranger, kLevelAcquaintance, kLevelFriend, kLevelFriend, kLevelClose, kLevelClose};
  return levels[job];
}

bool OwJobMakes(const OwRecipe *r) {
  for (int k = 0; k < 3; k++) {
    int kind = OwItem(r->in[k])->kind;
    if (kind == kKindTool || kind == kKindKey || kind == kKindHelm || kind == kKindVest || kind == kKindAccessory) return false;
  }
  return OwRecipeVisible(r->out);
}

OwJob *OwJobOf(const OwJobs *jobs, int32_t left, int home) {
  for (int i = 0; i < kJobMax; i++)
    if (jobs->job[i].job && jobs->job[i].left == left && jobs->job[i].home == home) return (OwJob *)&jobs->job[i];
  return NULL;
}

OwChest *OwJobChest(OwChestTable *chests, const OwJob *j) {
  for (uint32_t i = 0; j->linked && i < chests->used; i++)
    if (chests->entries[i].x == j->chest_x && chests->entries[i].y == j->chest_y) return &chests->entries[i];
  return NULL;
}

static bool InTown(const OwTownSite *s, int x, int y) { return abs(x - s->x) <= kTownReach && abs(y - s->y) <= 24; }

static void Link(OwJob *j, const OwChest *c) {
  j->linked = c != NULL;
  if (c) j->chest_x = c->x, j->chest_y = c->y, j->at = c->x;
  j->stop = c || j->job == kJobGuard ? kStopNone : kStopChest;
}

void OwJobGive(const OwWork *w, int i, int home, int job) {
  const OwTownSite *s = &w->towns->site[i];
  const OwResident *r = &s->home[home];
  int32_t left = s->x - kTownReach;
  OwJob *j = OwJobOf(w->jobs, left, home);
  if (!job) {
    if (j) *j = (OwJob){0};
    return;
  }
  for (int k = 0; !j; k++)  // One each, so there is always a free one.
    if (!w->jobs->job[k].job) j = &w->jobs->job[k];
  if (j->job) {
    j->job = job, j->stop = j->linked || job == kJobGuard ? kStopNone : kStopChest, j->make = 0;
    if (j->linked) j->at = j->chest_x;
    return;
  }
  *j = (OwJob){.left = left, .from = r->from, .gen = r->gen, .home = home, .who_home = r->home, .job = job, .at = r->door_x};
  const OwChest *best = NULL;
  int near = INT32_MAX;
  for (uint32_t k = 0; k < w->chests->used; k++) {
    const OwChest *c = &w->chests->entries[k];
    if (!InTown(s, c->x, c->y)) continue;
    int d = abs(c->x - r->door_x) + abs(c->y - r->floor);
    if (d < near || (d == near && (c->x < best->x || (c->x == best->x && c->y < best->y)))) near = d, best = c;
  }
  Link(j, best);
}

static bool After(int x, int y, int x2, int y2) { return x > x2 || (x == x2 && y > y2); }

void OwJobNextChest(const OwWork *w, int i, OwJob *j) {
  const OwChest *first = NULL, *next = NULL;  // The table's order changes when a chest is mined.
  for (uint32_t k = 0; k < w->chests->used; k++) {
    const OwChest *c = &w->chests->entries[k];
    if (!InTown(&w->towns->site[i], c->x, c->y)) continue;
    if (!first || After(first->x, first->y, c->x, c->y)) first = c;
    if (j->linked && After(c->x, c->y, j->chest_x, j->chest_y) && (!next || After(next->x, next->y, c->x, c->y))) next = c;
  }
  Link(j, next ? next : first);
}

void OwJobStopText(char *out, size_t size, const OwJob *j) {
  static const char *const text[] = {"NOTHING", "NO CHEST", "CHEST FULL", "NO FIELD", "NO SEEDS", "", "NO SITE", "SITE BLOCKED"};
  if (j->stop == kStopNeeds) snprintf(out, size, "NEEDS %d %s", j->count, OwItem(j->need)->name);
  else snprintf(out, size, "%s", text[j->stop]);
}

// Hard-working half as much again, lazy a quarter less.
static int Pace(const OwPersona *who, int n) {
  return OwHasTrait(who, kTraitHardWorking) ? n * 3 / 2 : OwHasTrait(who, kTraitLazy) ? n * 3 / 4 : n;
}

// What anyone picks up around a town: no more than a stack of each, or a shared chest would fill with dirt.
static void Gather(const OwWork *w, OwJob *j, OwChest *c, const OwPersona *who) {
  static const uint8_t finds[3][4][2] = {
    [kVariantPlain] = {{23, 8}, {kMatStone, 8}, {90, 6}, {kMatDirt, 8}},
    [kVariantDesert] = {{23, 4}, {kMatStone, 8}, {90, 4}, {kMatSand, 12}},
    [kVariantSnow] = {{23, 8}, {kMatStone, 8}, {90, 4}, {kMatDirt, 4}},
  };
  j->stop = kStopFull;
  for (int k = 0; k < 4; k++) {
    int item = finds[OwColumnVariant(w->seed, j->left + kTownReach)][k][0];
    int n = Pace(who, finds[OwColumnVariant(w->seed, j->left + kTownReach)][k][1]), room = OwItem(item)->max_stack - OwChestCount(c, item);
    if (n > room) n = room;
    if (n > 0 && OwChestPut(c, item, n)) j->stop = kStopNone;
  }
}

// Ripe plants into the chest, a seed out of it into every bare plot, water on every dry one. plots: how many get a visit.
static void Farm(const OwWork *w, OwJob *j, OwChest *c, int plots, uint32_t clock) {
  j->stop = kStopField;
  for (int i = 0; i < kFarmMax && plots; i++) {
    OwPlot *p = &w->farm->plots[i], was = *p;
    if (!p->flags || abs(p->x - c->x) > kJobReach || abs(p->y - c->y) > 24) continue;
    if (j->stop == kStopField) j->stop = kStopNone;
    int ground = OwWorldTile(w->edits, w->seed, p->x, p->y), stage = OwCropStage(p, clock);
    OwChest next = *c;
    OwInv hand = {0};
    if (stage == 3) {
      bool fits = OwFarmUse(w->farm, &hand, w->seed, p->x, p->y, ground, clock);
      for (int k = 0; k < kOwSlots; k++)
        if (hand.count[k]) fits &= OwChestPut(&next, hand.item[k], hand.count[k]);
      if (!fits) {
        *p = was;
        j->stop = kStopFull;
        continue;
      }
    }
    for (int k = -1; k < kChestSlots && !p->seed; k++) {  // What grew there first.
      int item = k < 0 ? was.seed : next.item[k];
      if (!item || !OwChestCount(&next, item)) continue;
      hand = (OwInv){.item = {item}, .count = {1}};
      if (OwFarmUse(w->farm, &hand, w->seed, p->x, p->y, ground, clock)) OwChestTake(&next, item, 1);
    }
    if (!p->seed && !j->stop) j->stop = kStopSeeds;
    hand = (OwInv){.item = {87}, .count = {1}};
    if (OwCropStage(p, clock) == 1) OwFarmUse(w->farm, &hand, w->seed, p->x, p->y, ground, clock);
    *c = next;
    plots -= was.seed != p->seed || was.watered != p->watered || was.flags != p->flags;
  }
}

static uint8_t Stations(const OwWork *w, const OwTownSite *s) {
  uint8_t mask = 0, tile;
  for (int y = s->y - 24; y <= s->y + 24; y++)
    for (int x = s->x - kTownReach; x <= s->x + kTownReach; x++)
      if (OwStoreFind(w->edits, x, y, &tile)) mask |= OwStationOf(tile);
  return mask;
}

// n times what they were asked for, each all or not at all.
static void Craft(const OwWork *w, const OwTownSite *s, OwJob *j, OwChest *c, int n) {
  uint8_t stations = Stations(w, s);
  for (bool made = true; n && made; n--) {
    made = false;
    j->stop = kStopNone;
    for (int i = 0; i < kOwRecipeCount && !made; i++) {  // Planks have two recipes.
      const OwRecipe *r = &kOwRecipes[i];
      if (r->out != j->make || !OwJobMakes(r)) continue;
      OwChest next = *c;
      int need = r->station && !(stations >> r->station & 1) ? OwStationBlock(r->station) : 0, count = 1;
      for (int k = 0; k < 3 && !need; k++)
        if (r->in[k] && !OwChestTake(&next, r->in[k], r->in_count[k])) need = r->in[k], count = r->in_count[k];
      if (need && !j->stop) j->stop = kStopNeeds, j->need = need, j->count = count;
      else if (!need && !OwChestPut(&next, r->out, r->out_count)) j->stop = kStopFull;
      else if (!need) *c = next, made = true, j->stop = kStopNone;
    }
  }
}

static void Set(const OwWork *w, int x, int y, int tile) {
  OwStoreSet(w->edits, x, y, tile == OwGenTile(w->seed, x, y) ? kOwNoEdit : tile);
  if (w->set) w->set(x, y, tile);
}

// One thing done at one cell: the ground dug out, the wall, or the block. False: nothing to do, or it can't be done now.
static bool BuildCell(const OwWork *w, const OwSite *s, int i, OwJob *j, OwChest *c, bool *blocked) {
  int x = s->x + i % s->plan.w, y = s->y + i / s->plan.w;
  int item = OwPlanNext(&s->plan, i, w->edits, w->seed, x, y), state = OwPlanCell(&s->plan, i, w->edits, w->seed, x, y);
  if (state == kCellDone) return false;
  if (state == kCellBlocked || OwPlotAt(w->farm, x, y) || OwPlotAt(w->farm, x, y + 1)) {
    *blocked = true;
    return false;
  }
  if (item && !OwChestCount(c, item)) {
    if (j->stop) return false;
    uint16_t need[256] = {0};
    OwSiteLeft(s, w->edits, w->seed, need);
    j->stop = kStopNeeds, j->need = item, j->count = need[item];
    return false;
  }
  if (w->room && !w->room(x, y)) return false;
  if (state == kCellDig) {
    int dug = OwMineAs(OwWorldTile(w->edits, w->seed, x, y));
    if (OwChestCount(c, dug) < OwItem(dug)->max_stack) OwChestPut(c, dug, 1);  // Else it is left lying about.
    Set(w, x, y, kOwAir);
    return true;
  }
  if (OwItemWall(item)) {
    OwWallSet(w->edits, x, y, item);
  } else {
    if (item == kOwTorch && !OwWallAt(w->edits, x, y) &&
        !OwTorchSupported(OwWorldTile(w->edits, w->seed, x - 1, y), OwWorldTile(w->edits, w->seed, x + 1, y),
                          OwWorldTile(w->edits, w->seed, x, y - 1), OwWorldTile(w->edits, w->seed, x, y + 1))) return false;
    if (item == kOwChest && !OwChestPlace(w->chests, x, y)) return false;
    Set(w, x, y, item);
  }
  OwChestTake(c, item, 1);
  return true;
}

// Bottom up, n things. What is missing doesn't hold up the rest.
static void Build(const OwWork *w, const OwTownSite *town, OwJob *j, OwChest *c, int n) {
  for (bool done = true; n > 0 && done; n--) {
    bool blocked = false, any = false;
    done = false, j->stop = kStopNone;
    for (int k = 0; k < kSiteMax && !done; k++) {
      const OwSite *s = &w->plans->site[k];
      int width = s->plan.w, height = s->plan.h;
      if (!width || !InTown(town, s->x + width / 2, s->y + height / 2) || !OwSiteLeft(s, w->edits, w->seed, NULL)) continue;
      if (!any) j->at = s->x + width / 2;
      any = true;
      for (int row = height - 1; row >= 0 && !done; row--)
        for (int col = 0; col < width && !done; col++) done = BuildCell(w, s, row * width + col, j, c, &blocked);
    }
    if (done) j->stop = kStopNone;
    else if (!any) j->stop = kStopSite, j->at = j->chest_x;
    else if (!j->stop && blocked) j->stop = kStopBlocked;
  }
}

static void Tick(const OwWork *w, OwJob *j, uint32_t tick) {
  int i = OwTownOf(w->towns, j->left), phase = tick % 100;
  const OwResident *r = i < 0 ? NULL : &w->towns->site[i].home[j->home];
  if (!r || r->state != kHomeLived || r->from != j->from || r->home != j->who_home || r->gen != j->gen) {  // They have moved out.
    *j = (OwJob){0};
    return;
  }
  const OwFolk *f = OwFolkFind(w->folks, j->left, j->home);
  if (f && f->died) return;
  OwPersona who;
  OwWhoLives(w->towns, w->seed, j->left, j->home, 0, 0, &who);
  OwChest *c = OwJobChest(w->chests, j);
  if (j->job == kJobGuard) return;  // All of it is in OwNpcStep and the way they fight.
  if (!c) {
    j->stop = kStopChest;
    return;
  }
  if (j->stop == kStopChest || (j->stop == kStopNeeds && OwChestCount(c, j->need) >= j->count)) j->stop = kStopNone;  // Someone has seen to it.
  if (j->job == kJobGather && phase == 30) Gather(w, j, c, &who);
  if (j->job == kJobFarm && phase < 60 && phase % 10 == 5) Farm(w, j, c, Pace(&who, 12), tick * kJobTick);
  if (j->job == kJobBuild && phase < 60) Build(w, &w->towns->site[i], j, c, Pace(&who, 4) * (phase + 1) / 4 - Pace(&who, 4) * phase / 4);
  if (j->job == kJobCraft && phase < 60 && phase % 12 == 0 && phase) Craft(w, &w->towns->site[i], j, c, Pace(&who, 4));
}

void OwJobsStep(const OwWork *w, uint32_t clock) {
  OwJobs *jobs = w->jobs;
  uint32_t now = clock / kJobTick;
  if (now < jobs->tick) jobs->tick = now;
  if (now - jobs->tick > kJobDays * 100) jobs->tick = now - kJobDays * 100;
  while (jobs->tick != now) {
    jobs->tick++;
    for (int i = 0; i < kJobMax; i++)
      if (jobs->job[i].job) Tick(w, &jobs->job[i], jobs->tick);
  }
}

static void Put(uint8_t *p, uint32_t v, int n) { for (int i = 0; i < n; i++) p[i] = (uint8_t)(v >> 8 * i); }
static uint32_t Get(const uint8_t *p, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)p[i] << 8 * i; return v; }

size_t OwJobsPut(uint8_t *p, const OwJobs *jobs) {
  uint8_t *start = p, *count = p + 4;
  Put(p, jobs->tick, 4), *count = 0, p += 5;
  for (int i = 0; i < kJobMax; i++) {
    const OwJob *j = &jobs->job[i];
    if (!j->job) continue;
    Put(p, j->left, 4), Put(p + 4, j->from, 4), Put(p + 8, j->chest_x, 4), Put(p + 12, j->chest_y, 2), Put(p + 14, j->gen, 2);
    p[16] = j->home, p[17] = j->who_home, p[18] = j->job, p[19] = j->stop, p[20] = j->linked;
    p[21] = j->make, p[22] = j->need, Put(p + 23, j->count, 2);
    p += kOwJobBytes, ++*count;
  }
  return p - start;
}

size_t OwJobsGet(OwJobs *jobs, const uint8_t *p, size_t n, int bytes) {
  if (n < 5 || p[4] > kJobMax || n < 5 + (size_t)p[4] * bytes) return 0;
  *jobs = (OwJobs){.tick = Get(p, 4)};
  const uint8_t *q = p + 5;
  for (int i = 0; i < p[4]; i++, q += bytes) {
    OwJob j = {.left = Get(q, 4), .from = Get(q + 4, 4), .chest_x = Get(q + 8, 4), .chest_y = Get(q + 12, 2), .gen = Get(q + 14, 2),
               .home = q[16], .who_home = q[17], .job = q[18], .stop = q[19], .linked = q[20]};
    if (bytes >= kOwJobBytes) j.make = q[21], j.need = q[22], j.count = Get(q + 23, 2);
    bool makes = j.job != kJobCraft;
    for (int k = 0; k < kOwRecipeCount; k++) makes |= kOwRecipes[k].out == j.make && OwJobMakes(&kOwRecipes[k]);
    if (!makes || j.home >= kTownHomes || j.who_home >= kTownHomes || !j.job || j.job >= kJobs || j.stop >= kStops || j.linked > 1 ||
        j.chest_y >= kOwWorldRows || (j.linked && llabs((long long)j.chest_x - j.left) > 2 * kTownReach) || OwJobOf(jobs, j.left, j.home)) return 0;
    j.at = j.linked ? j.chest_x : j.left + kTownReach;
    jobs->job[i] = j;
  }
  return q - p;
}
