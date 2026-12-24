#ifndef OW_JOBS_H
#define OW_JOBS_H
#include <stddef.h>
#include "ow_chest.h"
#include "ow_craft.h"
#include "ow_plan.h"
#include "ow_town.h"

// Work for those who live in a player's town (ticket 191). Pure, unit-tested in tests/ow_jobs_test.c.
//
// The day has 100 ticks. Work happens on ticks, one after the other and in the order of the list, and each job counts its own from
// the clock, so it doesn't matter who is near, or whether a night is stepped through or slept through. What a worker carries is
// never on the way: it is in the chest or it isn't.
enum { kJobNone, kJobGather, kJobFarm, kJobCraft, kJobGuard, kJobBuild, kJobs };
enum { kJobTick = kOwDayFrames / 100, kJobDays = 3, kJobReach = 16, kJobMax = kTownMax * kTownHomes };  // Days: the most that is caught up.
enum { kStopNone, kStopChest, kStopFull, kStopField, kStopSeeds, kStopNeeds, kStopSite, kStopBlocked, kStops };

// No padding: snapshots and hashes take the bytes.
typedef struct {
  int32_t left, from;        // The town's first column, and with home, who_home and gen the resident: a job goes with who has it.
  int32_t chest_x, chest_y;
  int32_t at;                // The column where they work. Only a picture.
  uint16_t gen, count;       // kStopNeeds: the chest should hold so many
  uint8_t need;              // of this.
  uint8_t home, who_home;
  uint8_t job, stop;         // stop: why nothing gets done, since the last try.
  uint8_t linked;            // There is a chest_x, chest_y.
  uint8_t make, pad;         // make: what a crafter makes.
} OwJob;
typedef struct { OwJob job[kJobMax]; uint32_t tick; } OwJobs;  // tick: the last one worked.

// All that work reads and changes.
typedef struct {
  OwJobs *jobs;
  const OwTowns *towns;
  const OwFolks *folks;
  OwChestTable *chests;
  OwFarm *farm;
  OwWorldEdits *edits;
  uint64_t seed;
  OwPlans *plans;
  bool (*room)(int x, int y);            // Nobody stands there, and one may build. NULL: always.
  void (*set)(int x, int y, int tile);  // Shows a block that went into the world to whoever is near. NULL: nobody is.
} OwWork;

int OwChestCount(const OwChest *c, int item);
bool OwChestTake(OwChest *c, int item, int n);  // All of it or nothing, as the next one.
bool OwChestPut(OwChest *c, int item, int n);

const char *OwJobName(int job);
int OwJobLevel(int job);  // How good a friend must ask.
bool OwJobMakes(const OwRecipe *r);  // What a crafter can be asked for: nothing that uses up tools, armor or keys.
OwJob *OwJobOf(const OwJobs *jobs, int32_t left, int home);  // NULL: no job.
OwChest *OwJobChest(OwChestTable *chests, const OwJob *j);   // NULL: gone, or never linked.
// Gives resident `home` of town i a job, and the nearest chest unless they have one.
void OwJobGive(const OwWork *w, int i, int home, int job);
void OwJobNextChest(const OwWork *w, int i, OwJob *j);  // Through the chests of the town, west to east.
void OwJobStopText(char *out, size_t size, const OwJob *j);  // In capitals, as in "CHEST FULL".

static inline bool OwJobsDue(const OwJobs *jobs, uint32_t clock) { return clock / kJobTick != jobs->tick; }
void OwJobsStep(const OwWork *w, uint32_t clock);  // Everything due since the last time.

enum { kOwJobBytes = 25, kOwJobsBytes = 4 + 1 + kJobMax * kOwJobBytes };  // At most.
size_t OwJobsPut(uint8_t *p, const OwJobs *jobs);                // Returns the bytes written,
size_t OwJobsGet(OwJobs *jobs, const uint8_t *p, size_t n, int bytes);  // and read: 0 for bad ones. bytes: of a job, 21 in v41.
#endif
