#ifndef OW_PLAN_H
#define OW_PLAN_H
#include "ow_players.h"
#include <stddef.h>
#include "ow_farm.h"
#include "ow_world.h"
#include "ow_store.h"

// Blueprints and the sites where they are built (ticket 191). Pure, unit-tested in tests/ow_plan_test.c.
enum { kPlanW = 24, kPlanH = 16, kPlanCells = kPlanW * kPlanH, kPlanSlots = 4, kReadyPlans = 3, kSiteMax = 8 };
enum { kPlanLeave, kPlanClear = 255 };  // Cells that are not blocks: anything goes, and to be empty.

typedef struct {
  uint8_t w, h, name, pad;     // w 0: none.
  uint8_t cell[kPlanCells];    // w a row. Block ids, which are tiles and items alike.
  uint8_t wall[kPlanCells];
} OwPlan;
typedef struct { int32_t x, y; OwPlan plan; } OwSite;  // The upper left cell.
enum { kHandNone, kHandFirst, kHandSecond, kHandPlace };
typedef struct { int32_t x, y, x2, y2; uint8_t mode, slot, pad[2]; } OwPlanHand;  // What a player does with a blueprint: marks two corners, or places slot.
typedef struct { OwPlan slot[kOwPlayers][kPlanSlots]; OwSite site[kSiteMax]; OwPlanHand hand[kOwPlayers]; } OwPlans;

enum { kPlanNames = 12 };
const char *OwPlanName(const OwPlan *plan);
const char *OwPlanNameOf(int name);
const OwPlan *OwReadyPlan(int i);  // A cottage, a workshop and a watchtower.
bool OwPlanBlock(int tile);
// What people have built between the two corners. False: nothing there, or more than a plan holds.
bool OwPlanTake(OwPlan *out, const OwWorldEdits *edits, uint64_t seed, int x0, int y0, int x1, int y1);

enum { kCellDone, kCellFree, kCellDig, kCellBlocked };  // Dig: natural ground is in the way.
int OwPlanCell(const OwPlan *plan, int i, const OwWorldEdits *edits, uint64_t seed, int x, int y);  // The cell i of a plan at world cell (x, y),
int OwPlanNext(const OwPlan *plan, int i, const OwWorldEdits *edits, uint64_t seed, int x, int y);  // and the item that is missing there, walls first. 0: none.
bool OwPlanFits(const OwPlans *plans, const OwPlan *plan, int i, const OwWorldEdits *edits, const OwFarm *farm, uint64_t seed, int x, int y);
int OwSiteAdd(OwPlans *plans, const OwPlan *plan, int x, int y);  // First unused index, or -1 if full.
OwSite *OwSiteAt(const OwPlans *plans, int x, int y);
int OwSiteLeft(const OwSite *s, const OwWorldEdits *edits, uint64_t seed, uint16_t need[256]);  // Blocks and walls still to come, by item; need may be NULL.
void OwSitesClean(OwPlans *plans, const OwWorldEdits *edits, uint64_t seed);  // Drops the finished ones.

// One save half holds four players' plans and four shared building sites.
enum { kOwPlansBytes = kOwSavedSeats * kPlanSlots * (3 + 2 * kPlanCells) + kOwSavedSeats * (11 + 2 * kPlanCells) };  // At most.
size_t OwPlansPut(uint8_t *p, const OwPlans *plans);              // As OwJobsPut and OwJobsGet.
size_t OwPlansGet(OwPlans *plans, const uint8_t *p, size_t n);
#endif
