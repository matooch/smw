#include "ow_plan.h"
#include <stdlib.h>
#include <string.h>
#include "ow_items.h"

const char *OwPlanNameOf(int name) {
  static const char *const names[kPlanNames + kReadyPlans] = {"HOME", "HALL", "SHOP", "BARN", "STORE", "SHED", "LODGE", "TOWER", "GATE", "BRIDGE", "DEN", "INN",
                                                              "COTTAGE", "WORKSHOP", "WATCHTOWER"};
  return names[name];
}
const char *OwPlanName(const OwPlan *plan) { return OwPlanNameOf(plan->name); }

const OwPlan *OwReadyPlan(int i) {
  // D door, B bed, T torch, N bench, V furnace, F fence, R rope, . empty with a back wall, blank: left as it is.
  static const char *const art[kReadyPlans][13] = {
    {"#######", "#..T..#", "D.....#", "DB....#", "#######"},
    {"##########", "#..T..T..#", "D........#", "DB..NV...#", "##########"},
    {"F   F", "FTR F", "##R##", "#.R.#", "#.R.#", "#TR.#", "#.R.#", "#.R.#", "#.R.#", "#TR.#", "D.R.D", "D.R.D", "#####"},
  };
  static const uint8_t blocks[kReadyPlans] = {kMatPlank, kMatStone, kMatPlank}, walls[kReadyPlans] = {54, kOwItemStoneWall, 54};
  static OwPlan plans[kReadyPlans];
  OwPlan *p = &plans[i];
  if (p->w) return p;
  OwPlan next = {.w = strlen(art[i][0]), .name = kPlanNames + i};
  for (; next.h < 13 && art[i][next.h]; next.h++)
    for (int x = 0; x < next.w; x++) {
      char c = art[i][next.h][x];
      int k = next.h * next.w + x;
      next.cell[k] = c == '#' ? blocks[i] : c == 'D' ? kMatDoor : c == 'B' ? kMatBed : c == 'T' ? kOwTorch : c == 'N' ? kMatBench : c == 'V' ? kMatFurnace :
                     c == 'F' ? kMatFence : c == 'R' ? kMatRope : c == '.' ? kPlanClear : kPlanLeave;
      if (c != '#' && c != 'D' && c != 'F' && c != ' ') next.wall[k] = walls[i];
    }
  *p = next;
  return p;
}

// Grass is dirt that something grew on, and a door is one open or shut.
static bool Is(int tile, int want) { return tile == want || (tile == kMatDoorShut && want == kMatDoor) || (tile == kOwGrass && want == kOwDirt); }

bool OwPlanBlock(int tile) {
  return OwItem(tile)->kind == kKindBlock && !OwItemWall(tile) && tile != kMatBanner && tile != kOwItemPipe && tile != kOwGrass;  // Grass is dirt that something grew on.
}

bool OwPlanTake(OwPlan *out, const OwWorldEdits *edits, uint64_t seed, int x0, int y0, int x1, int y1) {
  int left = x0 < x1 ? x0 : x1, top = y0 < y1 ? y0 : y1, w = abs(x1 - x0) + 1, h = abs(y1 - y0) + 1;
  if (w > kPlanW || h > kPlanH) return false;
  bool any = false;
  *out = (OwPlan){.w = w, .h = h};
  for (int i = 0; i < w * h; i++) {
    int x = left + i % w, y = top + i / w, wall = OwWallAt(edits, x, y);
    uint8_t tile = 0;
    bool stored = OwStoreFind(edits, x, y, &tile);
    if (tile == kOwGrass) tile = kOwDirt;
    if (tile == kMatDoorShut) tile = kMatDoor;
    out->wall[i] = wall;
    if (stored && OwPlanBlock(tile)) out->cell[i] = tile;
    else if (wall || (stored && tile == kOwAir)) out->cell[i] = kPlanClear;
    any |= wall || (out->cell[i] && out->cell[i] != kPlanClear);
  }
  return any;
}

int OwPlanCell(const OwPlan *plan, int i, const OwWorldEdits *edits, uint64_t seed, int x, int y) {
  int want = plan->cell[i], wall = plan->wall[i], behind = wall ? OwWallAt(edits, x, y) : 0, state = kCellDone;
  if (want) {
    uint8_t stored;
    int tile = OwWorldTile(edits, seed, x, y);
    if (Is(tile, want)) {}
    else if ((OwAirLike(tile) && !OwLiquid(tile)) || OwFoliage(tile)) state = want == kPlanClear ? kCellDone : kCellFree;
    // Grass spreads, so a stored one is nobody's. A tree is not ground, and falls as a whole or not at all.
    else if ((OwStoreFind(edits, x, y, &stored) && tile != kOwGrass) || OwPassable(tile) || tile == kMatWood || OwMineAs(tile) == kMatWood || !OwItem(OwMineAs(tile))->hardness) return kCellBlocked;
    else state = kCellDig;
  }
  if (behind && behind != wall) return kCellBlocked;
  return state == kCellDone && behind != wall ? kCellFree : state;
}

int OwPlanNext(const OwPlan *plan, int i, const OwWorldEdits *edits, uint64_t seed, int x, int y) {
  if (plan->wall[i] && !OwWallAt(edits, x, y)) return plan->wall[i];
  int tile = OwWorldTile(edits, seed, x, y), want = plan->cell[i];
  return !want || want == kPlanClear || Is(tile, want) ? 0 : want;
}

OwSite *OwSiteAt(const OwPlans *plans, int x, int y) {
  for (int i = 0; i < kSiteMax; i++) {
    const OwSite *s = &plans->site[i];
    if (s->plan.w && x >= s->x && x < s->x + s->plan.w && y >= s->y && y < s->y + s->plan.h) return (OwSite *)s;
  }
  return NULL;
}

bool OwPlanFits(const OwPlans *plans, const OwPlan *plan, int i, const OwWorldEdits *edits, const OwFarm *farm, uint64_t seed, int x, int y) {
  if (!plan->cell[i] && !plan->wall[i]) return true;
  if (y < 1 || y >= kOwWorldRows - 1 || OwSiteAt(plans, x, y)) return false;
  for (int k = 0; k < 2; k++)  // Its soil or the plant on it.
    if (OwPlotAt((OwFarm *)farm, x, y + k)) return false;
  return OwPlanCell(plan, i, edits, seed, x, y) != kCellBlocked;
}

int OwSiteLeft(const OwSite *s, const OwWorldEdits *edits, uint64_t seed, uint16_t need[256]) {
  int left = 0;
  for (int i = 0; i < s->plan.w * s->plan.h; i++) {
    int x = s->x + i % s->plan.w, y = s->y + i / s->plan.w, want = s->plan.cell[i], tile;
    if (s->plan.wall[i] && OwWallAt(edits, x, y) != s->plan.wall[i] && ++left && need) need[s->plan.wall[i]]++;
    if (!want || Is(tile = OwWorldTile(edits, seed, x, y), want)) continue;
    if (want == kPlanClear && (OwAirLike(tile) || OwFoliage(tile))) continue;
    left++;
    if (need) need[want]++;  // kPlanClear: to dig out.
  }
  return left;
}

void OwSitesClean(OwPlans *plans, const OwWorldEdits *edits, uint64_t seed) {
  for (int i = 0; i < kSiteMax; i++)
    if (plans->site[i].plan.w && !OwSiteLeft(&plans->site[i], edits, seed, NULL)) plans->site[i] = (OwSite){0};
}

static size_t PutPlan(uint8_t *p, const OwPlan *plan) {
  int n = plan->w * plan->h;
  p[0] = plan->w;
  if (!n) return 1;
  p[1] = plan->h, p[2] = plan->name;
  memcpy(p + 3, plan->cell, n), memcpy(p + 3 + n, plan->wall, n);
  return 3 + 2 * n;
}

static size_t GetPlan(OwPlan *plan, const uint8_t *p, size_t n) {
  if (!n || !p[0]) return n ? 1 : 0;
  if (n < 3 || p[0] > kPlanW || !p[1] || p[1] > kPlanH || p[2] >= kPlanNames + kReadyPlans) return 0;
  int cells = p[0] * p[1];
  if (n < 3 + 2 * (size_t)cells) return 0;
  *plan = (OwPlan){.w = p[0], .h = p[1], .name = p[2]};
  memcpy(plan->cell, p + 3, cells), memcpy(plan->wall, p + 3 + cells, cells);
  for (int i = 0; i < cells; i++)
    if ((plan->cell[i] && plan->cell[i] != kPlanClear && !OwPlanBlock(plan->cell[i])) || (plan->wall[i] && !OwItemWall(plan->wall[i]))) return 0;
  return 3 + 2 * cells;
}

int OwSiteAdd(OwPlans *plans, const OwPlan *plan, int x, int y) {
  for (int i = 0; i < kSiteMax; i++) {
    if (plans->site[i].plan.w) continue;
    plans->site[i] = (OwSite){x, y, *plan};
    return i;
  }
  return -1;
}

size_t OwPlansPut(uint8_t *p, const OwPlans *plans) {
  uint8_t *start = p;
  for (int i = 0; i < kOwSavedSeats * kPlanSlots; i++) p += PutPlan(p, &plans->slot[i / kPlanSlots][i % kPlanSlots]);
  for (int i = 0; i < kOwSavedSeats; i++) {
    const OwSite *s = &plans->site[i];
    p += PutPlan(p, &s->plan);
    if (!s->plan.w) continue;
    for (int k = 0; k < 4; k++) p[k] = (uint8_t)((uint32_t)s->x >> 8 * k), p[4 + k] = (uint8_t)((uint32_t)s->y >> 8 * k);
    p += 8;
  }
  return p - start;
}

size_t OwPlansGet(OwPlans *plans, const uint8_t *p, size_t n) {
  const uint8_t *q = p, *end = p + n;
  *plans = (OwPlans){0};
  for (int i = 0; i < kOwSavedSeats * kPlanSlots + kOwSavedSeats; i++) {
    OwSite *s = i < kOwSavedSeats * kPlanSlots ? NULL : &plans->site[i - kOwSavedSeats * kPlanSlots];
    OwSite read = {0};
    size_t got = GetPlan(&read.plan, q, end - q);
    if (!got) return 0;
    q += got;
    if (!s) plans->slot[i / kPlanSlots][i % kPlanSlots] = read.plan;
    if (!s || !read.plan.w) continue;
    if (end - q < 8) return 0;
    uint32_t x = 0, y = 0;
    for (int k = 0; k < 4; k++) x |= (uint32_t)q[k] << 8 * k, y |= (uint32_t)q[4 + k] << 8 * k;
    q += 8;
    read.x = (int32_t)x, read.y = (int32_t)y;
    if (read.x < -(1 << 30) || read.x > 1 << 30 || y < 1 || y + read.plan.h >= kOwWorldRows) return 0;
    *s = read;
  }
  return q - p;
}
