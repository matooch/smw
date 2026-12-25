#include "test.h"
#include <string.h>
#include "ow_house.h"
#include "ow_items.h"
#include "ow_npc.h"
#include "ow_town.h"
#include "ow_village.h"

enum { kDay = kOwDayFrames };
static OwFolks f;
static OwTowns t;
static OwWorldEdits s;
static OwClaims claims;
static OwBeds beds;
static OwFarm farm;

static void Reset(void) {
	memset(&f, 0, sizeof(f)), memset(&t, 0, sizeof(t)), memset(&claims, 0, sizeof(claims)), memset(&beds, 0, sizeof(beds));
}

static void Morning(uint64_t seed, int day, int chance) { OwHauntMorning(&t, &f, &s, &claims, &beds, seed, day, chance); }

static int Count(int state) {
	int n = 0;
	for (int i = 0; i < kHauntMax; i++) n += t.haunts.rec[i].state == state;
	return n;
}

static void House(int x, int y) {
	static const char art[] = "########..i..#D.....#DB....########";
	for (int i = 0; i < 35; i++) {
		char c = art[i];
		OwStoreSet(&s, x + i % 7, y + i / 7, c == '#' ? kOwPlank : c == 'D' ? kOwDoor : c == 'B' ? kOwBed : c == 'i' ? kOwTorch : kOwAir);
		OwWallSet(&s, x + i % 7, y + i / 7, kOwItemStoneWall);
	}
}

// Over many worlds: what becomes of a home in the first village whose villager died on day 1.
static void TestVillages(void) {
	int homes = 0, haunted = 0, three = 0;
	for (uint64_t seed = 1; seed <= 1200; seed++) {
		Reset();
		OwVillage v = OwVillageAt(seed, OwNearestVillageStart(seed, 16));
		int dead = v.count > 5 ? 5 : v.count;
		for (int h = 0; h < dead - 1; h++) OwFolkGet(&f, v.left, h)->died = kDay + 1000 + 1;
		OwFolkGet(&f, v.left, dead - 1);  // Someone still lives in the last.
		for (int day = 1; day < 4; day++) {
			Morning(seed, day, kHauntChance);
			CHECK(!Count(kHauntHaunted));
		}
		Morning(seed, 4, kHauntChance);
		int now = Count(kHauntHaunted);
		homes += dead - 1, haunted += now;
		CHECK(!OwHauntHome(&t.haunts, v.left, dead - 1) && __builtin_popcount(OwHauntedHomes(&t.haunts, v.left)) == now);
		for (int day = 5; day < 30; day++) Morning(seed, day, kHauntChance);  // One roll.
		CHECK(Count(kHauntHaunted) == now && Count(kHauntEmpty) + Count(kHauntSafe) == 0);
		for (int i = 0; i < kHauntMax; i++) {
			const OwHaunt *h = &t.haunts.rec[i];
			if (!h->state) continue;
			three += h->ghosts == 3;
			CHECK(OwWorldTile(&s, seed, h->x, h->y) == kOwBed && h->ghosts >= 2 && h->ghosts <= 3);
			CHECK(OwHauntAt(&t.haunts, h->x + h->east, h->y + h->up, 0) == h && !OwHauntAt(&t.haunts, h->x + h->west - 1, h->y, 0) && OwHauntAt(&t.haunts, h->x + h->west - 1, h->y, 1) == h);
			int door = OwWorldTile(&s, seed, h->x + h->west - 1, h->y), roof = OwWorldTile(&s, seed, h->x, h->y + h->up - 1);
			CHECK(door == kOwDoor && roof == kMatRoof && OwWorldTile(&s, seed, h->x + h->east + 1, h->y) == kOwDoor && OwWorldTile(&s, seed, h->x, h->y + h->down + 1) == kOwPlank);
		}
	}
	printf("villages: %d of %d homes haunted, %.1f%%; %d with three ghosts\n", haunted, homes, 100. * haunted / homes, three);
	CHECK(haunted * 100 > homes * 13 && haunted * 100 < homes * 17 && three > haunted / 3 && three < haunted * 2 / 3);
	// Not a home that is claimed or where a player sleeps, not a hut in a cavern, and not where someone new came in time.
	Reset();
	OwVillage v = OwVillageAt(1234, OwNearestVillageStart(1234, 16));
	OwVillage o = OwNearestOutpost(1234, 16);
	for (int h = 0; h < 3; h++) OwFolkGet(&f, v.left, h)->died = 1;
	OwFolkGet(&f, o.left, 0)->died = 1;
	CHECK(OwClaim(&claims, 2, &v, v.houses[0].left, 0) && claims.house[2] == 1);
	beds.valid[1] = 1, beds.x[1] = v.houses[1].left + 1, beds.y[1] = v.floor;
	Morning(1234, 1, 100), Morning(1234, 2, 100);
	CHECK(!Count(kHauntHaunted));
	Morning(1234, 3, 100);
	CHECK(Count(kHauntHaunted) == 1 && OwHauntHome(&t.haunts, v.left, 2));
	CHECK(!OwHauntHome(&t.haunts, o.left, 0));
	// Nobody moves in or claims it; two ghosts one night and one the next are not enough.
	OwTown town;
	OwNpcStep(&town, &f, &t, 1234, v.left - 40, v.floor - 20, v.left, 9 * kDay, NULL, NULL);
	{
		static OwFolks none;
		OwTown few = {0};
		OwSettle settle = {.left = v.left, .here = 0x8 | 0x4, .trader = 4};
		OwNpcStep(&few, &none, &t, 1234, v.left - 40, v.floor - 20, v.left, 9 * kDay, NULL, &settle);
		for (int i = 0; i < few.count; i++) CHECK((few.actors[i].state == kNpcGone) == !(settle.here >> i & 1) && (settle.here >> i & 1 || !few.actors[i].graves));
		if (few.count > 3) CHECK(few.actors[3].role == kNpcTrader);
	}
	CHECK(town.actors[2].state == kNpcGone && town.actors[0].state != kNpcGone && town.actors[0].graves == 1);
	memset(&claims, 0, sizeof(claims));
	CHECK(OwClaim(&claims, 0, &v, v.houses[2].left, OwHauntedHomes(&t.haunts, v.left)) && claims.house[0] != 3);
	OwHaunt *h = (OwHaunt *)OwHauntHome(&t.haunts, v.left, 2);
	h->ghosts = 3;
	uint32_t night = 9 * kDay + kDay * 7 / 10;
	CHECK(!OwHauntBeat(h, 0, 1, night) && !OwHauntBeat(h, 1, 2, night) && OwHauntBeaten(h, 9) == 3 && !OwHauntBeaten(h, 10));
	Morning(1234, 10, 100);
	CHECK(!OwHauntBeat(h, 2, 4, night + kDay) && h->beaten == 4 && h->helpers == 4);
	CHECK(!OwHauntBeat(h, 0, 4, night + kDay) && OwHauntBeat(h, 1, 1, night + kDay) && h->state == kHauntCleared && h->helpers == 5);
	OwNpcStep(&town, &f, &t, 1234, v.left - 40, v.floor - 20, v.left, night + kDay + 9, NULL, NULL);
	CHECK(town.actors[2].state == kNpcGone && !OwHauntedHomes(&t.haunts, v.left));
	Morning(1234, 11, 100);
	OwNpcStep(&town, &f, &t, 1234, v.left - 40, v.floor - 20, v.left, 11 * kDay + 9, NULL, NULL);
	CHECK(town.actors[2].state != kNpcGone && town.actors[2].graves == 1);
	Morning(1234, 12, 100);
	CHECK(!Count(kHauntHaunted));
	// A new death there is a new vacancy. A jump over many days rolls once.
	OwFolkGet(&f, v.left, 2)->died = 12 * kDay + 5;
	Morning(1234, 14, 100);
	CHECK(!Count(kHauntHaunted));
	Morning(1234, 40, 100);
	CHECK(Count(kHauntHaunted) == 1);
}

static void TestTowns(void) {
	int haunted = 0, houses = 0;
	int32_t left = 5000 - kTownReach;
	for (int x = 4900; x <= 5100; x++)
		for (int y = 0; y < 80; y++) OwStoreSet(&s, x, y, y < 45 ? kOwAir : kOwStone);
	for (int k = 0; k < 8; k++) House(4955 + 9 * k, 40);
	for (uint64_t seed = 1; seed <= 600; seed++) {
		Reset();
		CHECK(OwTownAdd(&t, 5000, 44, 1));
		OwResident *r = &t.site[0].home[0];
		*r = (OwResident){.from = left, .count = 5, .state = kHomeLived, .bed_x = 4956, .bed_y = 43};
		beds.valid[3] = 1, beds.x[3] = 4965, beds.y[3] = 44;  // The floor, as the game keeps it.
		for (int day = 1; day < 4; day++) {
			CHECK(!Count(kHauntHaunted));
			Morning(seed, day, kHauntChance);
		}
		int now = Count(kHauntHaunted);
		haunted += now, houses += 6;
		CHECK(now + Count(kHauntSafe) == 6 && !Count(kHauntEmpty) && !OwHauntAt(&t.haunts, 4956, 43, 0) && !OwHauntAt(&t.haunts, 4965, 43, 0));
		for (int day = 4; day < 20; day++) Morning(seed, day, kHauntChance);
		CHECK(Count(kHauntHaunted) == now);
	}
	printf("towns: %d of %d houses haunted, %.1f%%\n", haunted, houses, 100. * haunted / houses);
	CHECK(haunted * 100 > houses * 13 && haunted * 100 < houses * 17);
	// One a morning moves in, never into a haunted house. Who dies leaves an empty one.
	Reset();
	CHECK(OwTownAdd(&t, 5000, 44, 1));
	for (int k = 3; k < 8; k++) OwStoreSet(&s, 4955 + 9 * k + 1, 43, kOwAir);  // Three houses have a bed.
	for (int day = 1; day < 5; day++) {
		if (day > 1) {
			for (int h = 0; h < kTownHomes; h++) t.site[0].home[h] = (OwResident){0};  // Kept empty.
		}
		Morning(1234, day, 100);
	}
	CHECK(Count(kHauntHaunted) == 3);
	OwTownMorning(&t, 0, &f, &s, &farm, &beds, 1234, 5 * kDay + 1);
	CHECK(t.site[0].home[0].state == kHomeEmpty && !t.site[0].news);
	OwHaunt *h = (OwHaunt *)OwHauntAt(&t.haunts, 4965, 43, 0);
	CHECK(h && h->west == 0 && h->east == 4 && h->up == -2 && h->down == 0 && h->home == kHauntTownHome);
	for (int g = 0; g < h->ghosts; g++) CHECK(OwHauntBeat(h, g, 1, 5 * kDay + kDay * 7 / 10) == (g + 1 == h->ghosts));
	OwTownMorning(&t, 0, &f, &s, &farm, &beds, 1234, 6 * kDay + 1);
	Morning(1234, 6, 100);
	CHECK(t.site[0].home[0].state == kHomeLived && t.site[0].home[0].bed_x == 4965 && Count(kHauntHaunted) == 2 && !Count(kHauntCleared) && !Count(kHauntSafe));
	OwFolkGet(&f, left, 0)->died = 6 * kDay + 100;
	Morning(1234, 7, 100), Morning(1234, 8, 100);
	CHECK(Count(kHauntHaunted) == 2 && Count(kHauntEmpty) == 1);
	Morning(1234, 9, 100);
	CHECK(Count(kHauntHaunted) == 3);
	// A hole in the wall changes nothing, a bed taken away ends it, and so does the end of the town.
	OwStoreSet(&s, 4970, 42, kOwAir), OwStoreSet(&s, 4970, 43, kOwAir);
	Morning(1234, 10, 100);
	CHECK(Count(kHauntHaunted) == 3);
	OwStoreSet(&s, 4965, 43, kOwAir);
	Morning(1234, 11, 100);
	CHECK(Count(kHauntHaunted) == 2);
	OwTownDrop(&t, 0, &f);
	CHECK(!Count(kHauntHaunted));
	// The switch for tests takes the nearest house that is nobody's.
	CHECK(OwTownAdd(&t, 5000, 44, 1) && OwHauntNow(&t, &f, &s, &claims, &beds, 1234, 4990, kDay) && OwHauntAt(&t.haunts, 4974, 43, 0));
	OwVillage v = OwVillageAt(1234, OwNearestVillageStart(1234, 16));
	CHECK(OwHauntNow(&t, &f, &s, &claims, &beds, 1234, v.houses[1].left, kDay) && OwHauntHome(&t.haunts, v.left, 1) && OwFolkFind(&f, v.left, 1)->died && !OwHauntNow(&t, &f, &s, &claims, &beds, 1234, v.left - 100, kDay));
	OwStoreFree(&s);
}

int main(void) {
	TestVillages();
	TestTowns();
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
