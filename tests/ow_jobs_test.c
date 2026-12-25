#include "test.h"
#include <stdlib.h>
#include <string.h>
#include "ow_house.h"
#include "ow_items.h"
#include "ow_jobs.h"
#include "ow_npc.h"
#include "ow_rng.h"

enum { seed = 1234, kDay = kOwDayFrames };
static int X, Y;  // On the plains, where the seeds grow.

typedef struct {
	OwJobs jobs;
	OwTowns towns;
	OwFolks folks;
	OwChestTable chests;
	OwFarm farm;
	OwWorldEdits edits;
	OwPlans plans;
} World;
static World a, b;

static OwWork Work(World *w) { return (OwWork){&w->jobs, &w->towns, &w->folks, &w->chests, &w->farm, &w->edits, seed, &w->plans}; }

static void Ground(World *w) {
	for (int x = X - 60; x <= X + 60; x++)
		for (int y = Y - 14; y < Y + 16; y++) OwStoreSet(&w->edits, x, y, y < Y ? kOwAir : kOwDirt);
}

// People for whom the traits say how much they do: 0 plain, 1 hard-working, 2 lazy.
static int Like(int kind) {
	for (int gen = 1; gen < 1000; gen++) {
		OwPersona who = OwPersonaOf(seed, X - kTownReach, 0, kTownHomes, gen);
		int is = OwHasTrait(&who, kTraitHardWorking) ? 1 : OwHasTrait(&who, kTraitLazy) ? 2 : 0;
		if (is == kind) return gen;
	}
	CHECK(false);
	return 1;
}

static void Settle(World *w) {
	OwWorldEdits edits = w->edits;
	memset(w, 0, sizeof(*w));
	w->edits = edits;
	CHECK(OwTownAdd(&w->towns, X, Y - 1, 0));
	for (int h = 0; h < kTownHomes; h++)
		w->towns.site[0].home[h] = (OwResident){.from = X - kTownReach, .home = 0, .count = kTownHomes, .gen = Like(h % 3), .state = kHomeLived, .door_x = X + 6 * h, .floor = Y, .bed_x = X + 6 * h, .bed_y = Y - 1};
}

static OwChest *Chest(World *w, int x) {
	OwStoreSet(&w->edits, x, Y - 1, kOwChest);
	if (OwChestPlace(&w->chests, x, Y - 1)) return &w->chests.entries[w->chests.used - 1];
	return NULL;
}

static void Fill(OwChest *c, int item, int n) { CHECK(OwChestPut(c, item, n)); }

static void TestChest(void) {
	OwChest c = {0};
	int have[256] = {0};
	OwRng rng;
	OwRngSeed(&rng, 5);
	static const uint8_t items[] = {23, 52, 3, kOwItemCopperPick, kOwItemBomb, 90, 26, 53, 54, 55};
	for (int i = 0; i < 20000; i++) {
		int item = items[OwRngRange(&rng, 10)], n = 1 + OwRngRange(&rng, 60);
		OwChest was = c;
		if (OwRngRange(&rng, 2)) {
			if (OwChestPut(&c, item, n)) have[item] += n;
			else CHECK(!memcmp(&was, &c, sizeof(c)));
		} else {
			if (OwChestTake(&c, item, n)) have[item] -= n;
			else CHECK(!memcmp(&was, &c, sizeof(c)) && have[item] < n);
		}
		for (int k = 0; k < 10; k++) CHECK(OwChestCount(&c, items[k]) == have[items[k]]);
		for (int k = 0; k < kChestSlots; k++) CHECK(!c.item[k] == !c.count[k] && c.count[k] <= OwItem(c.item[k])->max_stack);
	}
}

// A gatherer and a farmer who share a chest, and three more gatherers: 6, 8 and 12 stones a day into theirs.
static void Busy(World *w) {
	Settle(w);
	Fill(Chest(w, X - 10), 112, 9);
	Chest(w, X + 25);
	for (int i = 0; i < 20; i++) {
		OwStoreSet(&w->edits, X - 24 + i, Y, kOwDirt);
		w->farm.plots[i] = (OwPlot){.x = X - 24 + i, .y = Y, .seed = i & 1 ? 111 : 0, .flags = kTilled};
	}
	w->farm.plots[30] = (OwPlot){.x = X + 7, .y = Y, .seed = 112, .flags = kTilled};  // Out of reach: 17 from the chest.
	OwWork k = Work(w);
	OwJobGive(&k, 0, 0, kJobGather), OwJobGive(&k, 0, 1, kJobFarm), OwJobGive(&k, 0, 2, kJobGather), OwJobGive(&k, 0, 3, kJobGather);
	w->towns.site[0].home[4].door_x = X + 24;
	OwJobGive(&k, 0, 4, kJobGather);
	CHECK(OwJobOf(&w->jobs, X - kTownReach, 1)->chest_x == X - 10 && OwJobOf(&w->jobs, X - kTownReach, 4)->chest_x == X + 25);
}

static bool Same(const World *p, const World *q) {
	return !memcmp(&p->jobs, &q->jobs, sizeof(p->jobs)) && !memcmp(&p->chests, &q->chests, sizeof(p->chests)) &&
	       !memcmp(&p->farm, &q->farm, sizeof(p->farm)) && OwStoreHash(&p->edits) == OwStoreHash(&q->edits) && !memcmp(&p->plans, &q->plans, sizeof(p->plans));
}

static void Run(World *w, uint32_t from, uint32_t to, uint32_t step) {
	OwWork k = Work(w);
	for (uint32_t c = from; c < to;) {
		c = to - c > step ? c + step : to;
		if (OwJobsDue(&w->jobs, c)) OwJobsStep(&k, c);
	}
}

static void TestTime(void) {
	static const uint32_t cuts[] = {7, 360, 5000, kDay, 3 * kDay};
	for (int k = 0; k < 5; k++) {
		Busy(&a), Busy(&b);
		Run(&a, 0, 3 * kDay, 1);
		Run(&b, 0, 3 * kDay, cuts[k]);
		CHECK(Same(&a, &b));
	}
	const OwChest *c = &a.chests.entries[0];
	CHECK(OwChestCount(c, 112) > 9 && OwChestCount(c, 111) && OwChestCount(c, 3) == 24 && OwChestCount(&a.chests.entries[1], 3) == 3 * 26);
	CHECK(!(a.farm.plots[30].flags & kWet) && a.farm.plots[0].seed && (a.farm.plots[1].flags & kWet));
	// Ten days away are three.
	Busy(&a), Busy(&b);
	Run(&a, 0, 10 * kDay, 10 * kDay);
	CHECK(OwChestCount(&a.chests.entries[1], 3) == 3 * 26);
	Run(&b, 0, 10 * kDay, kDay);
	CHECK(OwChestCount(&b.chests.entries[1], 3) == 99);
}

static void TestStops(void) {
	Settle(&a);
	OwWork k = Work(&a);
	int32_t left = X - kTownReach;
	OwJobGive(&k, 0, 0, kJobGather);
	OwJob *j = OwJobOf(&a.jobs, left, 0);
	CHECK(j->stop == kStopChest && !OwJobChest(&a.chests, j));
	Run(&a, 0, kDay, 360);
	OwChest *c = Chest(&a, X + 40);
	OwJobNextChest(&k, 0, j);
	CHECK(j->stop == kStopNone && OwJobChest(&a.chests, j) == c);
	Chest(&a, X - 40);
	OwJobNextChest(&k, 0, j);
	CHECK(j->chest_x == X - 40);
	OwJobNextChest(&k, 0, j);
	CHECK(j->chest_x == X + 40);
	// Each brings as much as they are like: 8, 12 and 6 stones.
	for (int h = 0; h < 3; h++) {
		*c = (OwChest){.x = X + 40, .y = Y - 1};
		OwJobGive(&k, 0, 0, kJobNone);
		CHECK(!OwJobOf(&a.jobs, left, 0));
		a.towns.site[0].home[0].gen = Like(h), a.towns.site[0].home[0].door_x = X + 30;
		OwJobGive(&k, 0, 0, kJobGather);
		j = OwJobOf(&a.jobs, left, 0);
		Run(&a, (1 + h) * kDay, (2 + h) * kDay, 360);
		CHECK(OwChestCount(c, kMatStone) == (h == 1 ? 12 : h == 2 ? 6 : 8));
	}
	// A full chest is left alone; a stack of each is enough.
	*c = (OwChest){.x = X + 40, .y = Y - 1};
	for (int i = 0; i < kChestSlots; i++) c->item[i] = kOwItemCopperPick, c->count[i] = 1;
	OwChest was = *c;
	Run(&a, 4 * kDay, 5 * kDay, 360);
	CHECK(!memcmp(&was, c, sizeof(was)) && j->stop == kStopFull);
	*c = (OwChest){.x = X + 40, .y = Y - 1};
	Run(&a, 5 * kDay, 40 * kDay, 360);
	CHECK(OwChestCount(c, kMatStone) == 99 && OwChestCount(c, kMatDirt) == 99 && !c->item[4] && j->stop == kStopFull);
	// The dead do nothing, and with someone else in the house the job is gone.
	*c = (OwChest){.x = X + 40, .y = Y - 1};
	OwFolkGet(&a.folks, left, 0)->died = 40 * kDay;
	Run(&a, 40 * kDay, 42 * kDay, 360);
	CHECK(!OwChestCount(c, kMatStone) && OwJobOf(&a.jobs, left, 0));
	a.towns.site[0].home[0].gen++;
	Run(&a, 42 * kDay, 42 * kDay + 360, 360);
	CHECK(!OwJobOf(&a.jobs, left, 0));
	// So is everyone's when the banner is taken down.
	OwJobGive(&k, 0, 1, kJobFarm);
	OwTownDrop(&a.towns, 0, &a.folks);
	Run(&a, 42 * kDay + 360, 43 * kDay, 360);
	CHECK(!OwJobOf(&a.jobs, left, 1));
	// A farmer without a field, without seeds, and with a chest too full for the harvest.
	Settle(&a);
	c = Chest(&a, X - 10);
	OwJobGive(&k, 0, 0, kJobFarm);
	j = OwJobOf(&a.jobs, left, 0);
	Run(&a, 0, 3600, 360);
	CHECK(j->stop == kStopField);
	OwPlot *p = &a.farm.plots[0];
	*p = (OwPlot){.x = X - 8, .y = Y, .flags = kTilled};
	Run(&a, 3600, 7200, 360);
	CHECK(j->stop == kStopSeeds && !p->seed);
	*p = (OwPlot){.x = X - 8, .y = Y, .seed = 112, .flags = kTilled | kWet | kCompost, .watered = 1};
	for (int i = 0; i < kChestSlots; i++) c->item[i] = kOwItemCopperPick, c->count[i] = 1;
	Run(&a, 7200, 2 * kDay, 360);
	CHECK(j->stop == kStopFull && OwCropStage(p, 2 * kDay) == 3);
	c->item[2] = c->count[2] = 0;
	Run(&a, 2 * kDay, 2 * kDay + 3600, 360);
	CHECK(!j->stop && OwChestCount(c, 112) == 3 && p->seed == 112 && (p->flags & kWet));  // Four, and one of them is back in the ground.
}

static OwJob *Make(OwWork *k, int home, int item) {
	OwJobGive(k, 0, home, kJobCraft);
	OwJob *j = OwJobOf(k->jobs, X - kTownReach, home);
	j->make = item;
	return j;
}

static void TestCraft(void) {
	Settle(&a);
	OwStoreSet(&a.edits, X + 25, Y - 1, kOwAir);
	OwWork k = Work(&a);
	OwChest *c = Chest(&a, X - 10);
	char text[32];
	Fill(c, 23, 3);
	OwJob *j = Make(&k, 0, 52);  // Planks from wood, or from stalks.
	Fill(c, 59, 2);
	Run(&a, 0, kDay, 360);
	OwJobStopText(text, sizeof(text), j);
	CHECK(OwChestCount(c, 52) == 3 * 4 + 2 * 2 && !OwChestCount(c, 23) && !OwChestCount(c, 59) && !strcmp(text, "NEEDS 1 WOOD"));
	// A door takes a bench in the town and six planks. The lazy and the plain one want the last of them.
	OwJob *other = Make(&k, 2, 55);
	j = Make(&k, 0, 55);
	Run(&a, kDay, 2 * kDay, 360);
	OwJobStopText(text, sizeof(text), j);
	CHECK(OwChestCount(c, 52) == 16 && !strcmp(text, "NEEDS 1 BENCH"));
	OwStoreSet(&a.edits, X + 25, Y - 1, kMatBench);
	Run(&a, 2 * kDay, 3 * kDay, 360);
	OwJobStopText(text, sizeof(text), j);
	CHECK(OwChestCount(c, 52) == 4 && OwChestCount(c, 55) == 2 && !strcmp(text, "NEEDS 6 PLANK") && other->stop == kStopNeeds);
	// It is told no longer once someone brings the rest, and four a visit is what the plain one does, four times a day.
	Fill(c, 52, 98);
	Run(&a, 3 * kDay, 3 * kDay + 360, 360);
	CHECK(!j->stop);
	OwJobGive(&k, 0, 2, kJobNone);
	Run(&a, 3 * kDay + 360, 3 * kDay + 13 * 360, 360);
	CHECK(OwChestCount(c, 55) == 6 && OwChestCount(c, 52) == 102 - 24);
	// No room for what comes out: nothing goes in.
	*c = (OwChest){.x = X - 10, .y = Y - 1};
	for (int i = 0; i < kChestSlots; i++) c->item[i] = 52, c->count[i] = 99;
	OwChest was = *c;
	Run(&a, 4 * kDay, 5 * kDay, 360);
	CHECK(!memcmp(&was, c, sizeof(was)) && j->stop == kStopFull);
	// Nothing that is asked for uses up a tool, armor or a key.
	for (int i = 0; i < kOwRecipeCount; i++)
		for (int n = 0; n < 3 && OwJobMakes(&kOwRecipes[i]); n++) {
			int kind = OwItem(kOwRecipes[i].in[n])->kind;
			CHECK(kind == kKindNone || kind == kKindBlock || kind == kKindMaterial || kind == kKindPowerUp);
		}
}

static bool taken;
static bool Room(int x, int y) { return !taken || x != X + 33 || y != Y; }

// A cottage half in the ground as it grew, and all it takes.
static OwJob *Cottage(World *w, int planks) {
	Settle(w);
	for (int x = X + 28; x < X + 40; x++)
		for (int y = Y - 6; y < Y + 5; y++) OwWallSet(&w->edits, x, y, 0), OwStoreSet(&w->edits, x, y, y < Y ? kOwAir : kOwNoEdit);
	w->plans.site[1] = (OwSite){X + 30, Y - 3, *OwReadyPlan(0)};
	OwChest *c = Chest(w, X - 10);
	OwStoreSet(&w->edits, X + 25, Y - 1, kOwAir);
	if (planks) Fill(c, kMatPlank, planks);
	Fill(c, 54, 20), Fill(c, kMatDoor, 2), Fill(c, kOwTorch, 1), Fill(c, kMatBed, 1);
	OwWork k = Work(w);
	k.room = Room;
	OwJobGive(&k, 0, 0, kJobBuild);
	return OwJobOf(&w->jobs, X - kTownReach, 0);
}

static void TestBuild(void) {
	uint16_t need[256] = {0};
	char text[32];
	OwRoom room;
	OwStoreFree(&a.edits), OwStoreFree(&b.edits);
	Ground(&a), Ground(&b);
	Cottage(&a, 0);
	OwSite s = a.plans.site[1];
	int left = OwSiteLeft(&s, &a.edits, seed, need), planks = need[kMatPlank], walls = need[54];
	CHECK(planks > 15 && walls > 8 && need[kMatDoor] == 2 && left == planks + walls + 4 + need[kPlanClear]);
	// The same however the time is cut up, in a day; and what is not in the house is still in the chest.
	static const uint32_t cuts[] = {7, 360, 5000, kDay};
	for (int k = 0; k < 4; k++) {
		Cottage(&a, planks + 5), Cottage(&b, planks + 5);
		Run(&a, 0, 2 * kDay, 1), Run(&b, 0, 2 * kDay, cuts[k]);
		CHECK(Same(&a, &b));
	}
	OwChest *c = &a.chests.entries[0];
	CHECK(!OwSiteLeft(&s, &a.edits, seed, NULL) && OwChestCount(c, kMatPlank) == 5 && OwChestCount(c, 54) == 20 - walls && !OwChestCount(c, kMatDoor) && !OwChestCount(c, kMatBed));
	CHECK(OwChestCount(c, kOwDirt) > 5 && a.jobs.job[0].stop == kStopSite);
	CHECK(OwHouseCheck(&a.edits, seed, X + 31, Y, &room) == kHouseGood);
	// Bottom up, and no further than the planks go; then the rest comes, and nobody is built over.
	OwJob *j = Cottage(&a, 8);
	OwWork k = Work(&a);
	k.room = Room, taken = true;
	c = &a.chests.entries[0];
	for (uint32_t t = 0; t <= kDay; t += 360) OwJobsStep(&k, t);
	OwJobStopText(text, sizeof(text), j);
	CHECK(j->stop == kStopNeeds && j->count == planks - 8 && strstr(text, " PLANK") && !OwChestCount(c, kMatPlank));
	for (int i = 0; i < s.plan.w; i++) CHECK(OwWorldTile(&a.edits, seed, s.x + i, s.y + s.plan.h - 1) == kMatPlank);
	Fill(c, kMatPlank, planks - 8);
	for (uint32_t t = kDay; t <= 2 * kDay; t += 360) OwJobsStep(&k, t);
	CHECK(OwSiteLeft(&s, &a.edits, seed, NULL) > 0 && !OwChestCount(c, kMatPlank) && !j->stop);
	taken = false;
	for (uint32_t t = 2 * kDay; t <= 3 * kDay; t += 360) OwJobsStep(&k, t);
	CHECK(!OwSiteLeft(&s, &a.edits, seed, NULL));
	// A block of someone's in the way, and two who want the last plank: a crafter's doors, and the house.
	j = Cottage(&a, planks + 6);
	OwStoreSet(&a.edits, s.x, s.y, kMatStone);
	k = Work(&a);
	OwJob *other = Make(&k, 1, kMatDoor);
	OwStoreSet(&a.edits, X + 25, Y - 1, kMatBench);
	c = &a.chests.entries[0];
	Run(&a, 0, 3 * kDay, 360);
	int built = 0;
	for (int y = Y - 6; y < Y + 5; y++)
		for (int x = X + 28; x < X + 40; x++) built += OwWorldTile(&a.edits, seed, x, y) == kMatPlank;
	int doors = OwChestCount(c, kMatDoor);
	for (int y = Y - 6; y < Y + 5; y++)
		for (int x = X + 28; x < X + 40; x++) doors += OwWorldTile(&a.edits, seed, x, y) == kMatDoor;
	CHECK(built + OwChestCount(c, kMatPlank) + 6 * (doors - 2) == planks + 6 && other->stop == kStopNeeds && doors > 2);
	// The chest is broken, the banner taken down: the site stays.
	a.chests.used = 0;
	Run(&a, 3 * kDay, 4 * kDay, 360);
	CHECK(j->stop == kStopChest);
	OwTownDrop(&a.towns, 0, &a.folks);
	Run(&a, 4 * kDay, 5 * kDay, 360);
	CHECK(!j->job && a.plans.site[1].plan.w);
	// Wood, a crafter who makes planks of it, and a builder.
	j = Cottage(&a, 0);
	k = Work(&a);
	Make(&k, 1, kMatPlank);
	Fill(&a.chests.entries[0], 23, 12);
	Run(&a, 0, 3 * kDay, 360);
	CHECK(!OwSiteLeft(&s, &a.edits, seed, NULL));
}

// Workers keep to the pace of a walk, and a guard is about from dusk to dawn and at home by day.
static void TestWalk(void) {
	static OwTown seen;
	Settle(&a);
	OwWork k = Work(&a);
	Chest(&a, X - 10);
	for (int h = 0; h < 2; h++) OwTownWalk(&a.edits, seed, &a.towns.site[0].home[h]);
	OwJobGive(&k, 0, 0, kJobGuard), OwJobGive(&k, 0, 1, kJobGather);
	CHECK(!OwJobOf(&a.jobs, X - kTownReach, 0)->stop);
	int was[2] = {-1, -1}, low = 1 << 20, high = 0, work = 1 << 20;
	for (uint32_t c = 0; c < 2 * kDay; c++) {
		OwNpcStep(&seen, &a.folks, &a.towns, seed, X - 100, Y - 16, X, c, &a.jobs, NULL);
		const OwNpc *g = &seen.actors[0];
		int phase = c % kDay / 360;
		CHECK(seen.left == X - kTownReach && g->persona.fights);
		if (phase >= 5 && phase < 49) CHECK(g->state == kNpcInside);
		if (phase >= 50 || phase < 4) CHECK(g->state != kNpcInside);
		for (int i = 0; i < 2 && was[i] >= 0; i++) CHECK(abs(seen.actors[i].x - was[i]) <= 1);
		for (int i = 0; i < 2; i++) was[i] = seen.actors[i].x;
		low = g->x < low ? g->x : low, high = g->x > high ? g->x : high;
		work = seen.actors[1].x < work ? seen.actors[1].x : work;
		if (g_fail) return;
	}
	CHECK(low == (kTownReach - 10) * 16 && high == (kTownReach + 10) * 16);
	if (g_fail) printf("%d %d %d\n", low, high, work);
	CHECK(work == (kTownReach - 4) * 16);
}

static bool Plains(int x) {
	Y = OwSurface2(seed, x);
	for (int i = x - 60; i <= x + 60; i++)
		if (OwBiomeAt(seed, i, Y, OwSurface2(seed, i)) != kBiomeIdPlains || OwColumnVariant(seed, i) != kVariantPlain) return false;
	return true;
}

int main(void) {
	for (X = 500; !Plains(X) && X < 100000;) X++;
	CHECK(X < 100000);
	Ground(&a), Ground(&b);
	TestChest();
	TestTime();
	TestStops();
	TestCraft();
	TestBuild();
	TestWalk();
	OwStoreFree(&a.edits), OwStoreFree(&b.edits);
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
