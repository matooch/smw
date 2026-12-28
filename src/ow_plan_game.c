#include "ow_plan_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_rtl.h"
#include "ow_edit.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_zones.h"
#include "smw_rtl.h"
#include "variables.h"

static bool Log(void) {
  static int enabled = -1;
  if (enabled < 0) enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

int OwPlanRows(int page) { return page == kPageSlot ? 2 : page == kPageName ? kPlanNames : page == kPageSite ? 1 : kPlanSlots + kReadyPlans; }

const OwPlan *OwPlanOf(int player, int slot) { return slot < kPlanSlots ? &g_ow.plans.slot[player][slot] : OwReadyPlan(slot - kPlanSlots); }

static void Flush(void) {
  if (!g_ow_zones && !g_ow.arena) OwFlushWindow();  // Zones already journal each edit.
}

// Corners and sites may be further off than an arm: the cell aimed at, in reach or not.
static void Aim(int slot, int *x, int *y) {
  int tx, ty;
  OwPlayerTarget(slot, &tx, &ty);
  *x = g_ow.window_x0 + tx, *y = g_ow.window_y0 + ty;
}

bool OwPlanHeld(int slot, const OwPlan **plan, int *x, int *y) {
  const OwPlanHand *h = &g_ow.plans.hand[OwZonePlayer(slot)];
  if (h->mode != kHandPlace) return false;
  *plan = OwPlanOf(OwZonePlayer(slot), h->slot);
  Aim(slot, x, y);
  *x -= (*plan)->w / 2, *y -= (*plan)->h - 1;
  return (*plan)->w != 0;
}

bool OwPlanSpot(int slot, const OwPlan *plan, int i, int x, int y) {
  if (!plan->cell[i] && !plan->wall[i]) return true;
  int tx = x - g_ow.window_x0, ty = y - g_ow.window_y0;
  if ((unsigned)tx >= kOwWindowW || (unsigned)ty >= kOwWindowH || !OwEditAllowed(slot, tx, ty) || OwIsNoBuild(x, y)) return false;
  return OwPlanFits(&g_ow.plans, plan, i, &g_ow.edits, &g_ow.farm, g_ow.seed, x, y);
}

static bool PlaceSite(int slot) {
  const OwPlan *plan;
  int x, y, at = 0;
  if (!OwPlanHeld(slot, &plan, &x, &y)) return false;
  Flush();
  for (int i = 0; i < plan->w * plan->h; i++)
    if (!OwPlanSpot(slot, plan, i, x + i % plan->w, y + i / plan->w)) {
      if (Log()) printf("ow site f%u: no room at %d,%d for %d, wall %d: tile %d\n", g_ow.clock, x + i % plan->w, y + i / plan->w, plan->cell[i], plan->wall[i],
                        OwWorldTile(&g_ow.edits, g_ow.seed, x + i % plan->w, y + i / plan->w)), fflush(stdout);
      return false;
    }
  while (at < kSiteMax && g_ow.plans.site[at].plan.w) at++;
  if (at == kSiteMax) return false;
  g_ow.plans.site[at] = (OwSite){x, y, *plan};
  if (Log()) printf("ow site %d f%u: %s at %d,%d, %d to go\n", at, g_ow.clock, OwPlanName(plan), x, y, OwSiteLeft(&g_ow.plans.site[at], &g_ow.edits, g_ow.seed, NULL)), fflush(stdout);
  OwSitesClean(&g_ow.plans, &g_ow.edits, g_ow.seed);  // It may stand there already.
  return true;
}

static bool Menu(int slot, int player, int press, int cell, bool confirm, bool back) {
  OwWellMenu *m = &g_ow.well_menu[player];
  OwPlanHand *h = &g_ow.plans.hand[player];
  const OwSite *s = m->target == kPageSite ? &g_ow.plans.site[m->origin] : NULL;
  int rows = OwPlanRows(m->target);
  if (back || player_current_state || misc_game_mode != 20 || g_ow.arena || (s && (!s->plan.w || s->x != m->origin_y || s->y != m->target_y))) {
    bool up = back && (m->target == kPageSlot);
    *m = up ? (OwWellMenu){.open = 1, .pipe = kMenuPlan, .cursor = m->origin} : (OwWellMenu){0};
    if (!up) *h = (OwPlanHand){0};
    return back;
  }
  m->cursor = cell ? IntMin(cell, rows) - 1 : (m->cursor + rows + (press >> 2 & 1) - (press >> 3 & 1)) % rows;
  if (!confirm) return true;
  io_sound_ch3 = 1;
  if (s) {
    if (Log()) printf("ow site %d f%u cancelled\n", m->origin, g_ow.clock), fflush(stdout);
    g_ow.plans.site[m->origin] = (OwSite){0};
  } else if (m->target == kPageName) {
    Flush();
    OwPlan plan;
    if (OwPlanTake(&plan, &g_ow.edits, g_ow.seed, h->x, h->y, h->x2, h->y2)) {
      plan.name = m->cursor;
      g_ow.plans.slot[player][h->slot] = plan;
      if (Log()) printf("ow plan f%u p%d slot %d: %s, %d x %d\n", g_ow.clock, player, h->slot, OwPlanName(&plan), plan.w, plan.h), fflush(stdout);
    }
    *h = (OwPlanHand){0};
  } else if (m->target == kPagePlans && m->cursor < kPlanSlots && OwPlanOf(player, m->cursor)->w) {
    *m = (OwWellMenu){.open = 1, .pipe = kMenuPlan, .target = kPageSlot, .origin = m->cursor};
    return true;
  } else {
    int at = m->target == kPageSlot ? m->origin : m->cursor;
    bool mark = m->target == kPageSlot ? m->cursor == 1 : at < kPlanSlots;
    *h = (OwPlanHand){.mode = mark ? kHandFirst : kHandPlace, .slot = at};
  }
  *m = (OwWellMenu){0};
  return true;
}

bool OwPlanInput(int slot, int player, bool use, int press, int cell, bool confirm, bool back) {
  OwWellMenu *m = &g_ow.well_menu[player];
  OwPlanHand *h = &g_ow.plans.hand[player];
  if (m->open && m->pipe == kMenuPlan) return Menu(slot, player, press, cell, confirm, back);
  if (m->open) return false;
  if (OwInvSelectedItem(&g_ow.inv[slot]) != kOwItemBlueprint || player_current_state || misc_game_mode != 20 || g_ow.arena) {
    if (h->mode) *h = (OwPlanHand){0};
    return false;
  }
  if (h->mode && back && !g_ow.inv[slot].open) {
    *h = (OwPlanHand){0};
    return true;
  }
  if (!use) return false;
  int x, y;
  Aim(slot, &x, &y);
  OwSite *s = OwSiteAt(&g_ow.plans, x, y);
  if (h->mode == kHandNone) {
    *m = s ? (OwWellMenu){.open = 1, .pipe = kMenuPlan, .target = kPageSite, .origin = s - g_ow.plans.site, .origin_y = s->x, .target_y = s->y}
           : (OwWellMenu){.open = 1, .pipe = kMenuPlan};
  } else if (h->mode == kHandFirst) {
    h->x = x, h->y = y, h->mode = kHandSecond;
    io_sound_ch3 = 1;
  } else if (h->mode == kHandSecond) {
    Flush();
    OwPlan plan;
    h->x2 = x, h->y2 = y;
    if (OwPlanTake(&plan, &g_ow.edits, g_ow.seed, h->x, h->y, x, y)) *m = (OwWellMenu){.open = 1, .pipe = kMenuPlan, .target = kPageName};
    else io_sound_ch3 = 42;
  } else if (PlaceSite(slot)) {
    *h = (OwPlanHand){0};
    io_sound_ch3 = 10;
  } else {
    io_sound_ch3 = 42;
  }
  return true;
}

int OwSitePick(int slot, int tx, int ty) {
  const OwInv *v = &g_ow.inv[slot];
  int x = g_ow.window_x0 + tx, y = g_ow.window_y0 + ty;
  const OwSite *s = OwSiteAt(&g_ow.plans, x, y);
  if (!s || (unsigned)tx >= kOwWindowW || (unsigned)ty >= kOwWindowH || OwInvSelectedItem(v) == kOwItemBlueprint) return -1;
  int i = (y - s->y) * s->plan.w + x - s->x, item = s->plan.wall[i] && !OwWallAt(&g_ow.edits, x, y) ? s->plan.wall[i] : 0;
  uint8_t tile = OwTileAt(x, ty);
  if (!item && s->plan.cell[i] != kPlanClear && tile != s->plan.cell[i] && (OwAirLike(tile) || OwFoliage(tile))) item = s->plan.cell[i];
  for (int k = 0; item && k < kOwSlots; k++)
    if (v->item[k] == item && v->count[k]) return k;
  return -1;
}
