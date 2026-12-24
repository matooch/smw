#ifndef OW_JOBS_GAME_H
#define OW_JOBS_GAME_H

// Work in the running game (ticket 191): the clock that drives it, the screen where jobs are given, and the test scripts.
// The rules are in ow_jobs.c.
#include "ow_mode.h"

enum { kMenuJobs = 4 };  // OwWellMenu.pipe. origin: the town's first column, origin_y: the resident.
enum { kJobRows = kJobs + 1 };  // Every job, no job, and the chest.
enum { kTooTimid = 5 };         // For a guard; otherwise a level that is missing.
void OwWorkStep(void);  // Every in-level frame of every zone.
void OwJobOpen(int player, const OwNpc *a);
bool OwJobInput(int player, int press, int cell, bool confirm, bool back);
// What the row does for the resident of the open screen: the job, or -1 for the chest. *needs: the friendship it takes, if that is missing.
int OwJobRow(int player, int row, int *needs);
const OwRecipe *OwJobRecipe(int row);  // The second page (target 1): what a crafter can make, or NULL.

void OwWorkBoot(int script);                 // SMW_OW_SCRIPT=223 to 239.
void OwWorkScript(int script, uint32_t *pad, OwPad *aim);
#endif
