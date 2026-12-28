#include "test.h"
#include <string.h>
#include "ow_fort.h"
#include "ow_house.h"
#include "ow_items.h"
#include "ow_npc.h"
#include "ow_town.h"
#include "ow_village.h"

static void Draw(OwWorldEdits *s, int x, int y, const char *art) {
	for (int i = x; *art; art++) {
		if (*art == '/') {
			i = x, y++;
			continue;
		}
		OwStoreSet(s, i, y, *art == '#' ? kOwPlank : *art == 'D' ? kOwDoor : *art == 'B' ? kOwBed : *art == 'i' ? kOwTorch : kOwAir);
		OwWallSet(s, i++, y, kOwItemStoneWall);
	}
}

static void TestTowns(void) {
	enum { seed = 1234 };
	OwTowns t = {0};
	OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 16));
	// A claim keeps clear of a village on both sides and of other towns.
	OwFolks nobody = {0};
	int free = v.right + kTownReach + kTownGap + 1;
	CHECK(OwTownRefusal(&t, seed, v.left + 5, v.floor - 1) && OwTownRefusal(&t, seed, free - 24, v.floor - 1) && OwTownRefusal(&t, seed, v.left - kTownReach - kTownGap, v.floor - 1));
	CHECK(!OwTownRefusal(&t, seed, free, OwSurface2(seed, free) - 1));
	CHECK(OwTownRefusal(&t, seed, free, OwSurface2(seed, free) + 40));
	CHECK(OwTownAdd(&t, free, 100, 3) && !OwTownAdd(&t, free + 2 * kTownReach, 100, 1) && OwTownRefusal(&t, seed, free + 2 * kTownReach + kTownGap, 100));
	CHECK(OwTownAdd(&t, free + 2 * kTownReach + 1, 100, 1) && t.count == 2);
	CHECK(OwTownAt(&t, free - kTownReach) == 0 && OwTownAt(&t, free + kTownReach) == 0 && OwTownAt(&t, free + kTownReach + 1) == 1 && OwTownAt(&t, free - kTownReach - 1) == -1);
	OwTownDrop(&t, 0, &nobody);
	CHECK(t.count == 1 && t.site[0].founder == 1 && !t.site[1].x && OwTownAt(&t, free) == -1);
	for (int i = 1; i < kTownMax; i++) CHECK(OwTownAdd(&t, 100000 + 200 * i, 100, 0));
	CHECK(!OwTownAdd(&t, 0, 100, 0) && OwTownRefusal(&t, seed, 200000, 100));
	// Nor does it stand in a stronghold, up to the top of its room.
	OwTowns none = {0};
	const OwFortSite *fort = OwFortSiteAt(seed, 0);
	int sx, sy, inside = 0;
	for (int x = fort->stump - 40; x <= fort->stump + 40; x++)
		for (int y = 60; y < 400; y++)
			if (OwFortAt(seed, x, y, &sx, &sy)) {
				CHECK(!strcmp(OwTownRefusal(&none, seed, x, y), "Not in a stronghold."));
				inside++;
			}
	CHECK(inside > 100);
	// The banner lists each house once and says what it lacks.
	OwWorldEdits s = {0};
	OwTownSite site = {.x = 5000, .y = 44};
	for (int x = 4940; x <= 5060; x++)
		for (int y = 0; y < 80; y++) OwStoreSet(&s, x, y, kOwAir);
	Draw(&s, 4960, 40, "#######/#..i..#/D.....#/DB...B#/#######");
	Draw(&s, 5010, 40, "#######/#.....#/D.....#/DB....#/#######");
	Draw(&s, 5030, 40, "### ###/#..i..#/D.....#/DB....#/#######");
	Draw(&s, 5049, 40, "B");  // Out of the claim.
	OwTownBed beds[kTownBeds];
	CHECK(OwTownHouses(&s, seed, &site, beds) == 3);
	CHECK(beds[0].x == 4961 && beds[0].needs == kHouseGood && beds[1].needs == kHouseLight && beds[2].needs == kHouseRoof);
	OwStoreFree(&s);
}

static OwFolks f;
static OwFarm farm;
static OwBeds beds;
static OwWorldEdits s;
static OwTowns t;
enum { kDay = kOwDayFrames };

static OwTownSite *Morning(int day) {
	OwTownMorning(&t, 0, &f, &s, &farm, &beds, 1234, day * kDay + 1);
	return &t.site[0];
}

static void TestPeople(void) {
	const uint64_t seed = 1234;
	int32_t left = 5000 - kTownReach;
	for (int x = 4900; x <= 5100; x++)
		for (int y = 0; y < 80; y++) OwStoreSet(&s, x, y, y < 45 ? kOwAir : kOwStone);
	for (int k = 0; k < 5; k++) Draw(&s, 4955 + 9 * k, 40, "#######/#..i..#/D.....#/DB....#/#######");
	Draw(&s, 5010, 40, "#######/#.....#/D.....#/DB....#/#######");
	CHECK(OwTownAdd(&t, 5000, 44, 1));
	// The player sleeps in the first house, so the first to come takes the second. One a day.
	beds.valid[2] = 1, beds.x[2] = 4956, beds.y[2] = 44;
	OwTownSite *town = Morning(1);
	CHECK(town->news == kTownCame && town->home[0].state == kHomeLived && town->home[0].bed_x == 4965 && town->home[0].door_x == 4964 && town->home[0].floor == 44 && town->level == 1);
	CHECK(town->home[1].state == kHomeEmpty && town->home[0].east == 5 && town->home[0].west == 0);
	OwPersona who;
	CHECK(town->news_who == OwWhoLives(&t, seed, left, 0, 0, 0, &who));
	CHECK(Morning(2)->level == 2 && town->home[1].state == kHomeLived && town->home[1].bed_x == 4974);
	// They walk by day, only where there is a floor, and trade once there are two of them.
	OwTown seen;
	int out = 0;
	for (int c = 0; c < kDay; c += 7) {
		OwNpcStep(&seen, &f, &t, seed, 4800, 30, 5000, 2 * kDay + c, NULL, NULL);
		CHECK(seen.left == left && seen.count == 2 && seen.actors[0].role == kNpcTrader && seen.actors[1].role == kNpcGuide);
		for (int i = 0; i < 2; i++) {
			const OwNpc *a = &seen.actors[i];
			int door = (town->home[i].door_x - left) * 16;
			CHECK(a->floor == 44 && a->door == door && a->x >= door - 80 && a->x <= door + 80 && a->x >= door + 16 * town->home[i].west);
			out += a->state != kNpcInside && a->x != door;
		}
	}
	CHECK(out > 1000 && seen.actors[0].state == kNpcInside);
	// A friend from the village comes before a stranger, as who they are; someone new lives in their old house.
	OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 16));
	int count = v.count > 5 ? 5 : v.count;
	OwPersona was;
	uint32_t face = OwWhoLives(&t, seed, v.left, 1, count, 0, &was);
	OwFolk *old = OwFolkGet(&f, v.left, 1);
	OwFolkWarm(old, 1, 72);
	old->day = 9;
	CHECK(OwInviteTo(&t, 0, v.left, 1) == -1 && OwInviteTo(&t, 1, v.left, 1) == 0);
	OwInvite(town, v.left, 1, count, 0);
	CHECK(OwInviteTo(&t, 1, v.left, 1) == -1 && OwInviteTo(&t, 1, v.left, 2) == 0);
	OwInvite(town, v.left, 2, count, 0);  // Someone nobody knows any more: they never come.
	Morning(3);
	CHECK(town->home[2].state == kHomeLived && town->home[2].from == v.left && town->home[3].state == kHomeEmpty && town->news_who == face);
	CHECK(OwWhoLives(&t, seed, left, 2, 0, 0, &who) == face && !memcmp(&who, &was, sizeof(who)));
	CHECK(OwFolkPoints(&f, left, 2, 1) == 72 && OwFolkFind(&f, left, 2)->day == 9 && !OwFolkPoints(&f, v.left, 1, 1));
	old = OwFolkFind(&f, v.left, 1);
	CHECK(old->gen == 1 && old->away == 1 && !old->died);
	OwNpcStep(&seen, &f, &t, seed, v.left - 100, v.floor - 16, v.left, 3 * kDay + 5, NULL, NULL);
	CHECK(seen.left == v.left && seen.actors[1].state != kNpcGone && seen.actors[1].who != face && !seen.actors[1].graves);
	// Four people and something to eat bring the smith.
	CHECK(Morning(4)->level == 2 && town->home[3].state == kHomeLived);
	farm.plots[3] = (OwPlot){.x = 5020, .y = 44, .seed = 1};
	CHECK(Morning(5)->level == 3 && town->home[4].state == kHomeEmpty && !town->news);  // No house left.
	farm.plots[3] = (OwPlot){0};
	CHECK(Morning(6)->level == 2);
	OwStoreSet(&s, 5005, 44, kMatPot);
	CHECK(Morning(7)->level == 3);
	OwNpcStep(&seen, &f, &t, seed, 4800, 30, 5000, 7 * kDay + 5, NULL, NULL);
	CHECK(seen.count == 4 && seen.actors[1].role == kNpcSmith && seen.actors[2].role == kNpcGuide && seen.actors[2].who == face);
	// A broken wall: two days, then they leave, and what is left of the house stays. A mended one keeps them.
	OwWallSet(&s, 4967, 41, 0), OwStoreSet(&s, 4976, 40, kOwAir);
	CHECK(Morning(8)->home[0].bad == 1 && town->home[1].bad == 1);
	OwNpcStep(&seen, &f, &t, seed, 4800, 30, 5000, 8 * kDay + 5, NULL, NULL);
	CHECK(seen.actors[0].emote == kEmoteSad && !seen.actors[2].emote);
	OwStoreSet(&s, 4976, 40, kOwPlank);
	CHECK(Morning(9)->home[0].bad == 2 && !town->home[1].bad && !town->news);
	uint32_t edits = s.count;
	CHECK(Morning(10)->news == kTownLeft && town->home[0].state == kHomeEmpty && town->home[1].state == kHomeLived && s.count == edits);
	OwWallSet(&s, 4967, 41, 54);
	CHECK(Morning(11)->news == kTownCame && town->home[0].gen == town->arrivals && town->arrivals == 4);
	// A death leaves the house empty for five days. Then a stranger may have it.
	OwFolkGet(&f, left, 2)->died = 11 * kDay + 500;
	for (int day = 12; day < 16; day++) CHECK(Morning(day)->home[2].from == v.left && !town->news);
	OwNpcStep(&seen, &f, &t, seed, 4800, 30, 5000, 15 * kDay + 5, NULL, NULL);
	CHECK(seen.actors[2].state == kNpcGone && seen.actors[2].graves == 1 && !OwTownFind(&seen, face));
	CHECK(Morning(16)->home[2].from == left && town->news == kTownCame && !OwFolkFind(&f, left, 2));
	OwFolkWarm(OwFolkGet(&f, left, 2), 0, 30);
	OwTownDrop(&t, 0, &f);
	CHECK(!t.count && !OwFolkFind(&f, left, 2));
	OwStoreFree(&s);
}

TEST_MAIN(
	TestTowns();
	TestPeople();
)
