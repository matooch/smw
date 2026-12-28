#ifndef OW_PLAN_GAME_H
#define OW_PLAN_GAME_H

// Blueprints in the running game (ticket 191): marking, placing, building by hand. The rules are in ow_plan.c.
#include "ow_mode.h"

// OwWellMenu.pipe. target: the page. origin: the slot, or the site with its corner in origin_y and target_y.
enum { kMenuPlan = 5, kPagePlans = 0, kPageSlot, kPageName, kPageSite };
int OwPlanRows(int page);
const OwPlan *OwPlanOf(int player, int slot);  // Four of their own, then the ready-made ones.
bool OwPlanInput(int slot, int player, bool use, int press, int cell, bool confirm, bool back);
// Where the plan in hand goes: its upper left cell, bottom centre at the cell aimed at. False: none in hand.
bool OwPlanHeld(int slot, const OwPlan **plan, int *x, int *y);
bool OwPlanSpot(int slot, const OwPlan *plan, int i, int x, int y);  // Whether this player may build cell i there.
// The place in the pack of what the site at window tile (tx, ty) needs next, or -1.
int OwSitePick(int slot, int tx, int ty);
#endif
