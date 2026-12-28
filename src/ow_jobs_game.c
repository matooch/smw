#include "ow_jobs_game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_rtl.h"
#include "ow_edit.h"
#include "ow_folk_game.h"
#include "ow_house.h"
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

// No player in the cell or next to it, wherever they are.
static bool Room(int x, int y) {
  for (int p = 0, px, py; p < kOwPlayers; p++)
    if (OwZoneMapPosition(p, &px, &py) && abs(px - x) <= 1 && abs(py - y) <= 2) return false;
  return !OwIsNoBuild(x, y);
}

static void Show(int x, int y, int tile) {
  int tx = x - g_ow.window_x0, ty = y - g_ow.window_y0;
  if (!g_ow.arena && (unsigned)tx < kOwWindowW && (unsigned)ty < kOwWindowH) OwApplyTile(tx, ty, OwTileToMap16(tile));  // Other zones read the journal.
}

static OwWork Work(void) {
  return (OwWork){&g_ow.jobs, &g_ow.towns, &g_ow.folks, &g_ow.chests.table, &g_ow.farm, &g_ow.edits, g_ow.seed, &g_ow.plans, Room, Show};
}

void OwWorkStep(void) {
  if (!OwPrimaryZone() || !OwJobsDue(&g_ow.jobs, g_ow.clock)) return;
  if (!g_ow_zones && !g_ow.arena) OwFlushWindow();  // Zones already journal each edit.
  OwWork w = Work();
  OwJobsStep(&w, g_ow.clock);
  OwSitesClean(&g_ow.plans, &g_ow.edits, g_ow.seed);
}

void OwJobOpen(int player, const OwNpc *a) {
  const OwJob *j = OwJobOf(&g_ow.jobs, g_ow.town.left, a->home);
  g_ow.well_menu[player] = (OwWellMenu){.open = 1, .pipe = kMenuJobs, .origin = g_ow.town.left, .origin_y = a->home, .cursor = j ? j->job - 1 : 0};
}

int OwJobRow(int player, int row, int *needs) {
  const OwWellMenu *m = &g_ow.well_menu[player];
  int job = row < kJobs - 1 ? row + 1 : row == kJobs - 1 ? kJobNone : -1;
  int level = OwLevelOf(OwFolkPoints(&g_ow.folks, m->origin, m->origin_y, player));
  *needs = job > 0 && level < OwJobLevel(job) ? OwJobLevel(job) : 0;
  if (job == kJobGuard && !*needs && m->origin_y < g_ow.town.count && OwHasTrait(&g_ow.town.actors[m->origin_y].persona, kTraitTimid)) *needs = kTooTimid;
  return job;
}

const OwRecipe *OwJobRecipe(int row) {
  uint8_t seen[32] = {0};
  for (int i = 0; i < kOwRecipeCount; i++) {
    const OwRecipe *r = &kOwRecipes[i];
    if (seen[r->out >> 3] >> (r->out & 7) & 1 || !OwJobMakes(r)) continue;
    seen[r->out >> 3] |= 1 << (r->out & 7);
    if (!row--) return r;
  }
  return NULL;
}

bool OwJobInput(int player, int press, int cell, bool confirm, bool back) {
  OwWellMenu *m = &g_ow.well_menu[player];
  if (!m->open || m->pipe != kMenuJobs) return false;
  int i = OwTownOf(&g_ow.towns, m->origin), needs;
  const OwNpc *a = g_ow.town.left == m->origin && m->origin_y < g_ow.town.count ? &g_ow.town.actors[m->origin_y] : NULL;
  if (back && m->target) {  // Back to the jobs.
    m->target = 0, m->cursor = kJobCraft - 1;
    return true;
  }
  if (back || i < 0 || !a || a->state == kNpcGone || player_current_state || misc_game_mode != 20 || g_ow.arena) {
    *m = (OwWellMenu){0};
    return back;
  }
  int rows = kJobRows;
  if (m->target) for (rows = 0; OwJobRecipe(rows);) rows++;
  m->cursor = cell ? IntMin(cell, rows) - 1 : (m->cursor + rows + (press >> 2 & 1) - (press >> 3 & 1)) % rows;
  int job = m->target ? kJobCraft : OwJobRow(player, m->cursor, &needs);
  if (!confirm || (!m->target && needs)) return true;
  OwWork w = Work();
  OwJob *j = OwJobOf(&g_ow.jobs, m->origin, m->origin_y);
  if (m->target) {
    OwJobGive(&w, i, m->origin_y, kJobCraft);
    OwJobOf(&g_ow.jobs, m->origin, m->origin_y)->make = OwJobRecipe(m->cursor)->out;
    m->target = 0, m->cursor = kJobCraft - 1;
  } else if (job == kJobCraft) m->target = 1, m->cursor = 0;
  else if (job >= 0) OwJobGive(&w, i, m->origin_y, job);
  else if (j) OwJobNextChest(&w, i, j);
  io_sound_ch3 = 1;
  if (Log()) {
    j = OwJobOf(&g_ow.jobs, m->origin, m->origin_y);
    printf("ow job f%u p%d home %d job %d chest %d,%d stop %d\n", g_ow.clock, player, m->origin_y, j ? j->job : 0, j ? j->chest_x : 0, j ? j->chest_y : 0, j ? j->stop : 0), fflush(stdout);
  }
  return true;
}
