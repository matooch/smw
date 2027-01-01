#include "test.h"
#include <string.h>
#include "ow_house.h"
#include "ow_items.h"
#include "ow_plan.h"

enum { seed = 1234, X = 5000 };
static OwWorldEdits edits;
static OwFarm farm;
static OwPlans plans;
static int G;  // The ground's top row.

static void Put(const OwPlan *p, int x, int y) {
	for (int i = 0; i < p->w * p->h; i++) {
		int wx = x + i % p->w, wy = y + i / p->w;
		if (p->cell[i]) OwStoreSet(&edits, wx, wy, p->cell[i] == kPlanClear ? kOwAir : p->cell[i]);
		if (p->wall[i]) OwWallSet(&edits, wx, wy, p->wall[i]);
	}
}

int main(void) {
	static OwPlan plan;
	G = OwSurface2(seed, X);
	int y = G - 60;  // Above the trees.
	// Built, two of the ready ones are homes; marked, all three come back as they were.
	for (int k = 0; k < kReadyPlans; k++) {
		const OwPlan *p = OwReadyPlan(k);
		OwSite s = {X + 14 * k, y, *p};
		uint16_t need[256] = {0};
		int left = OwSiteLeft(&s, &edits, seed, need);
		for (int id = 1; id < 255; id++) left -= need[id];
		CHECK(!left && need[k == 1 ? 3 : 52] > 15 && OwPlanFits(&plans, p, 0, &edits, &farm, seed, X + 14 * k, y));
		Put(p, X + 14 * k, y);
		CHECK(!OwSiteLeft(&s, &edits, seed, NULL));
		for (int i = 0; i < p->w * p->h; i++) {
			int wx = s.x + i % p->w, wy = y + i / p->w;
			OwRoom room;
			CHECK(OwPlanCell(p, i, &edits, seed, wx, wy) == kCellDone && !OwPlanNext(p, i, &edits, seed, wx, wy));
			if (p->cell[i] == kMatBed) CHECK(OwHouseCheck(&edits, seed, wx, wy, &room) == kHouseGood);
			CHECK(!p->cell[i] || p->cell[i] == kPlanClear || OwPlanBlock(p->cell[i]));
		}
		CHECK(OwPlanTake(&plan, &edits, seed, s.x + p->w - 1, y, s.x, y + p->h - 1));  // Any two corners.
		plan.name = p->name;
		CHECK(!memcmp(&plan, p, sizeof(plan)));
	}
	// No natural ground, no banner, no more than 24 x 16, and not nothing.
	CHECK(!OwPlanTake(&plan, &edits, seed, X, G + 2, X + 9, G + 8) && !OwPlanTake(&plan, &edits, seed, X, y, X + 24, y) && !OwPlanTake(&plan, &edits, seed, X, y, X, y + 16));
	OwStoreSet(&edits, X + 50, y, kMatBanner);
	CHECK(!OwPlanTake(&plan, &edits, seed, X + 50, y, X + 51, y));
	// Ground is dug, a block of someone's is in the way, a tree too; so are a field and another site.
	plan = (OwPlan){.w = 1, .h = 1, .cell = {kMatPlank}};
	CHECK(OwPlanCell(&plan, 0, &edits, seed, X, G + 3) == kCellDig && OwPlanCell(&plan, 0, &edits, seed, X + 45, y) == kCellFree);
	OwStoreSet(&edits, X + 45, y, kMatStone);
	CHECK(OwPlanCell(&plan, 0, &edits, seed, X + 45, y) == kCellBlocked);
	OwStoreSet(&edits, X + 45, y, kMatPlank);
	CHECK(OwPlanCell(&plan, 0, &edits, seed, X + 45, y) == kCellDone);
	plan.wall[0] = 54;
	CHECK(OwPlanCell(&plan, 0, &edits, seed, X + 45, y) == kCellFree && OwPlanNext(&plan, 0, &edits, seed, X + 45, y) == 54);
	OwWallSet(&edits, X + 45, y, 147);
	CHECK(OwPlanCell(&plan, 0, &edits, seed, X + 45, y) == kCellBlocked);
	farm.plots[3] = (OwPlot){.x = X + 46, .y = y + 1, .flags = kTilled};
	CHECK(!OwPlanFits(&plans, &plan, 0, &edits, &farm, seed, X + 46, y) && OwPlanFits(&plans, &plan, 0, &edits, &farm, seed, X + 47, y));
	plans.site[2] = (OwSite){X + 47, y, plan};
	CHECK(!OwPlanFits(&plans, &plan, 0, &edits, &farm, seed, X + 47, y) && OwSiteAt(&plans, X + 47, y) == &plans.site[2] && !OwSiteAt(&plans, X + 48, y));
	OwSitesClean(&plans, &edits, seed);
	CHECK(plans.site[2].plan.w);
	Put(&plan, X + 47, y);
	OwSitesClean(&plans, &edits, seed);
	CHECK(!plans.site[2].plan.w);
	for (int i = 0; i < 8; i++) CHECK(OwSiteAdd(&plans, &plan, X + 50 + i, y) == i);
	CHECK(OwSiteAdd(&plans, &plan, X + 58, y) == -1);
	for (int i = 0; i < 8; i++) CHECK(OwSiteAt(&plans, X + 50 + i, y));
	OwStoreFree(&edits);
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
