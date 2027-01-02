#include "test.h"
#include "ow_hp.h"
#include "ow_save.h"
#include "ow_gen2.h"
#include "ow_items.h"
#include <stdlib.h>
#include <string.h>

static OwSaveData a, b;
static uint8_t buf[kOwWorldFileMax + 64], big[kOwRegionFileMax];
static OwEdit ed[kOwRegionMaxEdits], back[kOwRegionMaxEdits];

static void SetChecksum(uint8_t *data, size_t len) {
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < len - 4; i++) h = (h ^ data[i]) * 16777619u;
	for (int i = 0; i < 4; i++) data[len - 4 + i] = (uint8_t)(h >> (8 * i));
}

// Build v73 fixtures by dropping rules2 after PvP in both independently checked halves.
static size_t V73(const OwSaveData *d, uint8_t *p, size_t cap) {
	size_t n = OwSaveSerialise(d, p, cap);
	if (!n) return 0;
	uint32_t back;
	memcpy(&back, p + n - 4, 4);
	size_t front = n - 4 - back;
	for (int i = 0; i < 2; i++) {
		size_t len = i ? back : front;
		size_t tail = kOwQuestBytes + kOwSettleBytes + kOwWonBytes + 8 + (i ? 0 : 8 * d->nregions);
		memmove(p + len - tail - 1, p + len - tail, tail);
		p[5] = 73;
		SetChecksum(p, len - 1);
		if (!i) memmove(p + len - 1, p + len, back);
		p += len - 1;
	}
	back--;
	memcpy(p, &back, 4);
	return n - 2;
}

// Ticket 258: up to version 65 a chest had 8 slots. Narrows the only chest of the test world.
enum { kOldChestBytes = 8 + 2 * 8 };
// Strip what v70 and v71 added for the side strongholds from one half before constructing older fixtures: the upper halves of their
// bits, their progress and their places.
static size_t OlderForts(const OwSaveData *d, uint8_t *p, size_t n, int forts) {
	enum { kHigh = kOwBossBytes - 12 };
	int kSides = kFortMax - forts;
	size_t rules = n - 8 - 8 * d->nregions - (forts == 14 ? kOwWonBytes : 0) - kOwSettleBytes - kOwQuestBytes - 2;
	p[rules] = (p[rules] & 127) | p[rules + 1] << 7;
	memmove(p + rules + 1, p + rules + 2, n - rules - 2), n--;
	size_t at = 28 + 4 * (2 * kOwSlots + 3 + kOwRecordBytes) + kOwDialogueBytes + kOwClaimBytes + kOwRaidBytes +
		kOwRefillHeadBytes + d->refill.count * kOwRefillEntryBytes + 4 + d->chests.used * kChestBytes +
		6 + d->no_build.count * kOwMaskBytes + kOwStoryBytes + kOwBedBytes + kOwMarketBytes + 12;
	memmove(p + at, p + at + kHigh, n - at - kHigh), n -= kHigh;
	at += 8 + d->folks.villages * kOwStandingBytes + forts * 8;
	for (int i = 0; i < kFolkMax; i++) if (d->folks.rec[i].used) at += kOwFolkBytes;
	memmove(p + at, p + at + 8 * kSides, n - at - 8 * kSides), n -= 8 * kSides;
	at += kFortUses * 32 + 4 + kOwAccBytes + forts * 2;
	memmove(p + at, p + at + 2 * kSides, n - at - 2 * kSides);
	return n - 2 * kSides;
}

static size_t WithoutSides(const OwSaveData *d, uint8_t *p, size_t n) {
	return OlderForts(d, p, n, 13);
}

static size_t Narrow(const OwSaveData *d, uint8_t *p, size_t n) {
	if (d->chests.used != 1) return n;
	uint8_t key[12] = {1};
	int32_t at[2] = {d->chests.entries[0].x, d->chests.entries[0].y};
	memcpy(key + 4, at, 8);
	size_t i = 0;
	while (memcmp(p + i, key, 12)) i++;
	i += 12;
	memmove(p + i + 8, p + i + kChestSlots, 8);
	memmove(p + i + 16, p + i + 2 * kChestSlots, n - i - 2 * kChestSlots);
	return n - 2 * (kChestSlots - 8);
}

// Ticket 269: up to v69 the days of the last rematches, before the region list, were missing.
static size_t WithoutDays(uint8_t *p, size_t n, uint32_t regions) {
	size_t behind = 4 + 8 * regions + 4;
	memmove(p + n - behind - kOwWonBytes, p + n - behind, behind);
	return n - kOwWonBytes;
}

static size_t WithoutTimers(const OwSaveData *d, uint8_t *whole, size_t n) {
	// v67 and earlier have no rescue or tongue timers. Locate the first occupied record.
	for (int j = 0; j < kYoshiMax; j++) {
		const OwYoshi *y = &d->yoshis.rec[j];
		if (!y->stage) continue;
		size_t i = 5;
		while (i + kYoshiBytes <= n && memcmp(whole + i, y, kYoshiOldBytes)) i++;
		if (i + kYoshiBytes > n || whole[i - 1] > (n - i) / kYoshiBytes) return 0;
		int count = whole[i - 1];
		for (int k = 0; k < count; k++, i += kYoshiOldBytes) {
			memmove(whole + i + kYoshiOldBytes, whole + i + kYoshiBytes, n - i - kYoshiBytes);
			n -= kYoshiBytes - kYoshiOldBytes;
		}
		break;
	}
	return n;
}

// Ticket 247: version 65 put a second half behind what 64 wrote. The checks of the older formats take the first half, as a v64 file.
static size_t V64(const OwSaveData *d, uint8_t *out, size_t cap) {
	static uint8_t whole[kOwWorldFileMax + 64];
	size_t n = V73(d, whole, sizeof(whole));
	n -= 4 + (whole[n - 4] | whole[n - 3] << 8 | whole[n - 2] << 16);
	n = WithoutDays(whole, n, d->nregions);
	n = Narrow(d, whole, WithoutSides(d, whole, n));
	n = WithoutTimers(d, whole, n);
	if (!n || n > cap) return 0;
	memcpy(out, whole, n), out[5] = 64;
	SetChecksum(out, n);
	return n;
}

// Version 65 was written with 8 slots a chest, and by one build with 32. Both open; neither loses a stack.
static void ChestWidths(void) {
	static OwSaveData in, out;
	static uint8_t whole[kOwWorldFileMax];
	in = (OwSaveData){.seed = 1234, .window_y0 = 105};
	in.chests.used = 1;
	in.chests.entries[0] = (OwChest){-84, 105, {kChestCoins, kMatStone, [7] = kMatDirt}, {7, 99, [7] = 3}};
	size_t n = V73(&in, whole, sizeof(whole));
	uint32_t half;
	memcpy(&half, whole + n - 4, 4);
	size_t first = n - 4 - half;
	for (int wide = 1; wide >= 0; wide--) {
		static uint8_t old[kOwWorldFileMax];
		uint32_t a = first, b = half;
		memcpy(old, whole, first);
		a = WithoutSides(&in, old, WithoutDays(old, a, 0));
		if (!wide) a = Narrow(&in, old, a);
		old[5] = 65, SetChecksum(old, a);
		memcpy(old + a, whole + first, half);
		b = WithoutSides(&in, old + a, WithoutDays(old + a, b, 0));
		if (!wide) b = Narrow(&in, old + a, b);
		old[a + 5] = 65, SetChecksum(old + a, b);
		memcpy(old + a + b, &b, 4);
		const char *why = OwSaveParse(old, a + b + 4, 1234, &out);
		CHECK(!why && !memcmp(&in.chests, &out.chests, sizeof(in.chests)));
		for (size_t i = 0; i < a + b + 4; i += 7) CHECK(OwSaveParse(old, i, 1234, &out));
	}
	in.chests.entries[0].item[31] = kMatWood, in.chests.entries[0].count[31] = 5;
	n = OwSaveSerialise(&in, whole, sizeof(whole));
	CHECK(!OwSaveParse(whole, n, 1234, &out) && !memcmp(&in.chests, &out.chests, sizeof(in.chests)));
}

// v70 and v71 wrote the same four raids and sites twice. Use identical seats and no regions
// so the first half, with its version and checksum adjusted, is also a valid second half.
static void EightSites(void) {
	static OwSaveData in, out;
	in.seed = 1234;
	in.window_y0 = 105;
	for (int i = 0; i < 4; i++) {
		in.raids.sites[i] = (OwRaid){320 * i, 3, 7, 1, 2};
		in.plans.site[i] = (OwSite){320 * i, 100, *OwReadyPlan(i % 3)};
	}
	for (int v = 70; v <= 71; v++) {
		size_t n = V73(&in, buf, sizeof(buf));
		uint32_t second;
		memcpy(&second, buf + n - 4, 4);
		uint32_t first = n - 4 - second;
		if (v == 70) first = OlderForts(&in, buf, first, 14);
		buf[5] = v;
		SetChecksum(buf, first);
		memcpy(buf + first, buf, first);
		memcpy(buf + 2 * first, &first, 4);
		CHECK(!OwSaveParse(buf, 2 * first + 4, in.seed, &out));
		CHECK(!memcmp(&in.raids, &out.raids, sizeof(in.raids)) && !memcmp(&in.plans, &out.plans, sizeof(in.plans)));
		n = OwSaveSerialise(&out, buf, sizeof(buf));
		CHECK(n && buf[5] == 74 && !OwSaveParse(buf, n, in.seed, &out));
		CHECK(!memcmp(&in.raids, &out.raids, sizeof(in.raids)) && !memcmp(&in.plans, &out.plans, sizeof(in.plans)));
	}
	for (int i = 4; i < 8; i++) {
		in.raids.sites[i] = (OwRaid){320 * i, 3, 5, 2, 1};
		in.plans.site[i] = (OwSite){320 * i, 100, *OwReadyPlan(i % 3)};
	}
	size_t n = OwSaveSerialise(&in, buf, sizeof(buf));
	CHECK(n && !OwSaveParse(buf, n, in.seed, &out));
	CHECK(!memcmp(&in.raids, &out.raids, sizeof(in.raids)) && !memcmp(&in.plans, &out.plans, sizeof(in.plans)));
}

// Everybody's things come back, for all eight; a damaged file does not load.
static void EightPlayers(void) {
	static OwSaveData in, out, none;
	static uint8_t whole[kOwWorldFileMax];
	in = (OwSaveData){.seed = 1234, .window_y0 = 105, .found = 3, .beaten = 3};
	in.folks.rec[0] = (OwFolk){.left = 64, .home = 1, .used = 1, .grudge = 0xa5};
	in.folks.villages = 1, in.folks.village[0].left = 64;
	in.dialogue.used = 1;
	for (int p = 0; p < kOwPlayers; p++) {
		in.player[p] = (OwPlayerRecord){.zone = p + 1, .lives = 5 + p, .keys = 3, .y0 = 105, .x = 100 + p, .y = 50, .coins = 70000 + p};
		in.inv[p].item[p] = 1, in.inv[p].count[p] = 10 + p, in.inv[p].selected = p;
		in.hp_max[p] = 10 + p, in.hp[p] = 1 + p, in.rewards[p] = p & 3, in.light_day[p] = p + 40;
		in.beds.x[p] = -100 * p, in.beds.y[p] = 60 + p, in.beds.valid[p] = 1;
		in.explored.pin_x[p] = 900 + p, in.explored.pin_y[p] = 20 + p;
		in.quests.e[p][1] = (OwQuestEntry){.left = 64 * p, .home = p % 5, .tier = 1 + p % 4, .count = p, .used = 1};
		in.plans.slot[p][2] = (OwPlan){.w = 1 + p, .h = 1};
		in.forts.save[0].chests[p] = p + 1, in.forts.key[p] = p % 3;
		in.folks.rec[0].points[p] = 10 * p, in.folks.rec[0].did[p] = p, in.folks.rec[0].tier[p] = p % 5;
		in.folks.village[0].warned[p] = p + 7, in.folks.village[0].since[p] = p + 9, in.folks.village[0].debt[p] = p;
		in.dialogue.purse[0].spent[p] = 11 * p, in.dialogue.player[p].npc = p + 3, in.farm.meals[p].wait = 30 + p;
	}
	in.rules = kOwRulesNow, in.rules2 = kOwSlopes, in.pvp = 1;
	in.minis = kOwMiniCaptain | kOwMiniLookout | OwStorySide(kOwWreck, kOwMiniCaptain | kOwMiniLookout);
	in.rewards[7] |= OwStoryReward(kOwWreck);
	in.rewards[0] |= OwStoryReward(kOwLookout);
	in.forts.save[kFortLookout].finished = 7;
	for (int i = 0; i <= kOwKeyCount; i++) in.won_day[i] = 70000 + i;
	for (int p = 0; p < kOwPlayers; p++) in.lesson[p] = p + 1 + 16 * (p & 1);
	size_t n = OwSaveSerialise(&in, whole, sizeof(whole));
	const char *why = OwSaveParse(whole, n, 1234, &out);
	if (why) puts(why);
	CHECK(n && whole[5] == 74 && !why && out.pvp == 1 && out.rules == kOwRulesNow && out.rules2 == kOwSlopes);
	n = V73(&in, whole, sizeof(whole));
	CHECK(n && whole[5] == 73 && !OwSaveParse(whole, n, 1234, &out));
	CHECK(!out.rules2 && out.rules == kOwRulesNow && out.pvp == 1);
	in.yoshis.last_id = 1;
	in.yoshis.rec[0] = (OwYoshi){.id = 1, .owner = 7, .stage = kYoshiGrown, .meals = 3, .place = kYoshiOut, .flee = 982, .cooldown = 455};
	n = OwSaveSerialise(&in, whole, sizeof(whole));
	CHECK(!OwSaveParse(whole, n, 1234, &out) && !memcmp(&in.yoshis, &out.yoshis, sizeof(in.yoshis)));
#define SAME(f) CHECK(!memcmp(&in.f, &out.f, sizeof(in.f)));
	SAME(minis) SAME(player) SAME(inv) SAME(hp) SAME(hp_max) SAME(rewards) SAME(light_day) SAME(beds) SAME(explored) SAME(quests) SAME(lesson) SAME(won_day);
	SAME(plans.slot) SAME(forts.save) SAME(forts.key) SAME(folks.rec) SAME(folks.village) SAME(dialogue) SAME(farm);
#undef SAME
	for (size_t i = 0; i < n; i += 7) CHECK(OwSaveParse(whole, i, 1234, &out));
	for (size_t i = 0; i < n; i += 7) { whole[i] ^= 0x40; CHECK(OwSaveParse(whole, n, 1234, &out)); whole[i] ^= 0x40; }
	CHECK(OwSaveSerialise(&in, whole, n - 1) == 0 && OwSaveSerialise(&in, whole, n) == n);
	// Both halves of v70 kept the lookout, rematch days and PvP, without the nest and wreck.
	in.minis = kOwMiniCaptain | kOwMiniLookout;
	in.rewards[7] = 3;
	n = V73(&in, whole, sizeof(whole));
	uint32_t back;
	memcpy(&back, whole + n - 4, 4);
	size_t front = n - 4 - back, len = OlderForts(&in, whole, front, 14);
	back = OlderForts(&in, whole + front, back, 14);
	memmove(whole + len, whole + front, back);
	whole[5] = whole[len + 5] = 70;
	SetChecksum(whole, len);
	SetChecksum(whole + len, back);
	memcpy(whole + len + back, &back, 4);
	CHECK(!OwSaveParse(whole, len + back + 4, 1234, &out));
	CHECK(out.rules == (kOwRulesNow & 127) && out.pvp && out.won_day[7] == 70007 && !out.forts.place[kFortNest]);
	CHECK(out.minis == (kOwMiniCaptain | kOwMiniLookout) && out.forts.save[kFortLookout].finished == 7);
	CHECK(out.rewards[0] == OwStoryReward(kOwLookout) && out.rewards[7] == 3);
	in.minis = in.rewards[0] = in.forts.save[kFortLookout].finished = 0;
	in.rules = kOwSmall;  // No landmarks then.
	memset(in.lesson, 0, sizeof(in.lesson));  // Ticket 268 put these into the bed byte of 68.
	n = V73(&in, whole, sizeof(whole));
	// Both halves of a v67 world have the shorter records, and keep the PvP bit.
	uint32_t second;
	memcpy(&second, whole + n - 4, 4);
	size_t first = n - 4 - second;
	size_t left = WithoutTimers(&in, whole, WithoutSides(&in, whole, WithoutDays(whole, first, 0)));
	second = WithoutTimers(&in, whole + first, WithoutSides(&in, whole + first, WithoutDays(whole + first, second, 0)));
	memmove(whole + left, whole + first, second);
	whole[5] = whole[left + 5] = 67;
	SetChecksum(whole, left);
	SetChecksum(whole + left, second);
	memcpy(whole + left + second, &second, 4);
	CHECK(!OwSaveParse(whole, left + second + 4, 1234, &out));
	CHECK(out.yoshis.rec[0].owner == 7 && !out.yoshis.rec[0].flee && !out.yoshis.rec[0].cooldown && out.pvp && !out.won_day[7]);
	in.rules = in.pvp = 0;
	// Version 64: players 5-8 are new.
	n = V64(&in, whole, sizeof(whole));
	CHECK(!OwSaveParse(whole, n, 1234, &out) && !memcmp(out.player, in.player, 4 * sizeof(in.player[0])) && !memcmp(out.inv, in.inv, 4 * sizeof(in.inv[0])));
	for (int p = 4; p < kOwPlayers; p++)
		CHECK(out.player[p].keys == 3 && !out.player[p].zone && out.hp[p] == kOwStartHp && !memcmp(&out.inv[p], &none.inv[p], sizeof(none.inv[p])));
	in.player[6].keys = 1;  // Not what the world says.
	n = OwSaveSerialise(&in, whole, sizeof(whole));
	CHECK(OwSaveParse(whole, n, 1234, &out));
}
#define OwSaveSerialise V64

// Before v61 the two villager records of this file had no tiers.
// Takes out what v64 added for two more ghost houses: their places, and their progress. behind: the bytes after the places.
static size_t DropHouses(uint8_t *p, size_t n, size_t behind) {
	memmove(p + n - behind - 4, p + n - behind, behind);
	n -= 4, behind += 2 * (13 - 2) + kOwAccBytes + kFortUses * 32 + 4;
	memmove(p + n - behind - 16, p + n - behind, behind);
	return n - 16;
}

static size_t DropTiers(uint8_t *p, size_t n, int32_t left) {
	uint8_t head[8] = {2, 0, 0, 0, (uint8_t)left, (uint8_t)(left >> 8), (uint8_t)(left >> 16), (uint8_t)((uint32_t)left >> 24)};
	for (size_t i = 0; i + 8 < n; i++) {
		if (memcmp(p + i, head, 8)) continue;
		for (int k = 0; k < 2; k++) {
			size_t at = i + 4 + 29 * k + 29;
			memmove(p + at, p + at + 4, n - at - 4), n -= 4;
		}
		return n;
	}
	CHECK(!"villagers not found");
	return n;
}

// Ticket 220: v44 wrote bags of 33. Makes a v44 file of a v45 one; `behind` is what follows the satchels.
enum { kOldBag = 12 + 2 * kSatchelSlotsOld, kOldSatchelBytes = 2 + kSatchelMax * kOldBag };
static size_t ToV44(uint8_t *buf, size_t n, size_t behind) {
	uint8_t *bags = buf + n - behind - kSatchelBytes + 2;
	for (int i = 0; i < kSatchelMax; i++) {
		uint8_t *to = bags + i * kOldBag, *from = bags + i * kBagBytes;
		memmove(to, from, 12 + kSatchelSlotsOld);
		memmove(to + 12 + kSatchelSlotsOld, from + 12 + kSatchelSlots, kSatchelSlotsOld);
	}
	memmove(bags + kSatchelMax * kOldBag, bags + kSatchelMax * kBagBytes, behind);
	n -= kSatchelMax * (kBagBytes - kOldBag);
	buf[5] = 44;
	SetChecksum(buf, n);
	return n;
}

int main(void) {
	static int32_t regs[2][2] = { { -3, 1 }, { 3900, 0 } };
	a.raids.sites[1] = (OwRaid){-320, 4, 0xffff, 7, 2};
	a.seed = 1234, a.window_x0 = -1000000 + 64 * 0 - 1000000 % 128 * 0, a.window_y0 = 105, a.xpos = 300, a.ypos = 0x1c0;
	a.window_x0 = -999936;  // A multiple of 128, far to the left.
	a.inv[0].item[0] = 2, a.inv[0].count[0] = 99, a.inv[0].selected = 3, a.inv[3].item[31] = 1, a.inv[3].count[31] = 7;
	a.inv[1].open = 1, a.inv[1].cursor = 9;  // Transient: not saved.
	a.inv[2].item[4] = 32, a.inv[2].count[4] = 5, a.inv[2].item[5] = 48, a.inv[2].count[5] = 1;  // Review 036: crafted items save.
	a.inv[0].equip = kOwItemFlower, a.hp[1] = 13, a.hp[2] = kOwMaxHp;
	a.hp_max[0] = 10, a.hp_max[1] = 14, a.hp_max[2] = 20, a.hp_max[3] = 12;  // Ticket 029: equip and hp are saved.
	// The v8 tools branch and v10 settlements share the same inventory layout.
	a.inv[2].item[6] = kOwItemCopperSword, a.inv[2].count[6] = 1;
	a.inv[2].item[7] = kOwItemBomb, a.inv[2].count[7] = 20;
	a.inv[2].item[8] = kOwItemTorch, a.inv[2].count[8] = 3;
	a.inv[2].item[9] = kMatCoal, a.inv[2].count[9] = 2;
	a.clock = 30000;
	a.inv[2].helm = 80;
	a.inv[2].vest = 85;
	a.inv[2].acc[1] = kOwItemHeavyBoots;
	a.key_clock = 777;
	a.last_key = 3;
	a.dialogue.used = 1;
	a.dialogue.purse[0] = (struct OwPurse){123, -42, {23, 45, 80, 0}};
	OwVillage v = OwVillageAt(a.seed, OwNearestVillageStart(a.seed, 16));
	CHECK(OwClaim(&a.claims, 2, &v, v.houses[1].left, 0));
	CHECK(a.claims.house[2] == 2);
	CHECK(OwCanBuild(&a.claims, 2, &v, v.houses[1].left, v.houses[1].top));
	CHECK(!OwCanBuild(&a.claims, 0, &v, v.houses[1].left, v.floor));
	CHECK(OwClaim(&a.claims, 0, &v, v.houses[1].left, 0) && a.claims.house[0] != 2);
	CHECK(OwClaim(&a.claims, 2, &v, v.right, 0) && a.claims.house[2] == v.count);
	CHECK(OwCanBuild(&a.claims, 2, &v, v.houses[1].left, v.floor));
	CHECK(OwClaim(&a.claims, 1, &v, v.houses[1].left, 0) && a.claims.house[1] == 2);
	a.dialogue.player[2] = (OwTalk){123, kOwSell, 17};
	a.dialogue.left[0] = -42, a.dialogue.count[0] = 7, a.dialogue.next = 1;
	a.refill.day = 7;  // Ticket 132: three coin block hits awaiting the refill.
	OwRefillAdd(&a.refill, -1234, 56, 7);
	OwRefillAdd(&a.refill, 0, 300, 6);
	OwRefillAdd(&a.refill, 999999, -2, 7);
	a.beds.x[1] = v.houses[0].left + 1, a.beds.y[1] = v.floor, a.beds.valid[1] = 1;  // Ticket 133: two bed respawn points.
	a.beds.x[3] = 999999, a.beds.y[3] = 300, a.beds.valid[3] = 1;
	a.player[1] = (OwPlayerRecord){ 3, 4, 0, -1024, 88, 123, 234, 0x87654321u };
	a.player[3].coins = 100;
	a.chests.used = 1;
	a.chests.entries[0] = (OwChest){-84, 105, {kChestCoins}, {7}};
	a.nregions = 2, a.regions = regs;
	a.found = 0x57;
	a.beaten = 0x55;
	a.minis = 0x201 | kOwMiniBigBoo | kOwMiniHouse, a.rewards[2] = 0x41 | OwStoryReward(kOwHouse);
	for (int p = 0; p < 4; p++) a.player[p].keys = a.beaten;
	CHECK(OwMaskSet(&a.no_build, 32, 511, true));
	CHECK(OwMaskSet(&a.no_build, -1, 0, true));
	CHECK(OwMaskSet(&a.no_build, -32, 0, true));
	CHECK(OwMaskSet(&a.no_build, -32, 0, false));
	CHECK(OwMaskSet(&a.no_build, 12, 1, true));
	CHECK(OwMaskSet(&a.no_build, 12, 1, false));
	CHECK(!OwMaskSet(&a.no_build, 12, 512, true));
	CHECK(a.no_build.count == 2);
	a.forts.save[0] = (OwFortSave){.finished = 7, .checkpoint = 0, .locks = 1, .chests = {0, 2, 0, 0}};
	a.forts.man[0] = (OwFortMan){1, 5, 1, 0, 0, 0};
	OwFortTick(&a.forts, 1);  // Room 5 is in use, with room 4 still to be tidied up.
	a.forts.man[0] = (OwFortMan){0};
	a.forts.key[2] = 1;
	a.forts.place[0] = 7, a.forts.place[1] = 1200;
	a.forts.save[kFortHouse] = (OwFortSave){.finished = 7, .checkpoint = 3, .chests = {1}};
	a.forts.place[kFortHouse] = 9, a.forts.place[kFortStory + 2] = 1200;
	size_t mask_bytes = 2 + 4 + 2 * kOwMaskBytes;
	// Ticket 160: a dead villager in a house that lost one before, a friend, and a village at odds with player 1.
	a.settle = (OwSettle){.day = 7, .left = -90, .here = 0x1c, .news = 5, .trader = 5};
	a.quests.e[2][3] = (OwQuestEntry){.left = -77, .home = 4, .tier = 2, .count = 5, .used = 2 | 3 << 3};
	a.folks.rec[0] = (OwFolk){.left = v.left, .tier = {0, 4, 1, 2}, .home = 1, .used = 1, .gen = 1, .died = 29001, .grudge = 2, .points = {4, 0, 100, 1}};
	a.folks.rec[1] = (OwFolk){.left = -99, .home = 4, .used = 1, .hurt = 77, .wound = 3, .day = 9, .did = {0x31, 2, 4, 15}};
	OwFolks folks = a.folks;
	a.folks.rec[1].mode = kFolkFight, a.folks.rec[1].x = 55, a.folks.rec[1].stepped = 9;  // The moment is not saved.
	a.folks.villages = folks.villages = 1;
	a.folks.village[0] = folks.village[0] = (OwStanding){.left = v.left, .warned = {0, 28001}, .since = {5, 28401}, .debt = {0, 6}};
	size_t folk_bytes = 4 + 2 * kOwFolkBytes + 4 + kOwStandingBytes;
	a.satchels.used = 1;
	a.satchels.bag[0] = (OwSatchel){.x = -91, .y = 120, .owner = 2, .death = 1, .born = 24000, .item = {2}, .count = {99}};
	CHECK(OwWellWake(&a.wells, -1234) && OwWellWake(&a.wells, 0));
	CHECK(OwPipeAdd(&a.wells, -700, 300) && OwPipeAdd(&a.wells, 44, 101));
	OwWells wells = a.wells;
	size_t pipe_bytes = 1 + 2 * kPipeBytes;
	a.farm.plots[255] = (OwPlot){-84, 100, 200, 105, 110, kTilled | kWet};
	a.farm.meals[3] = (OwMeal){0, 120, 45, 37, 115, 32};
	OwMapReveal(&a.explored, -1, 15);
	OwMapReveal(&a.explored, 0, 0);
	for (int i = 1; i < kMapPages; i++) OwMapReveal(&a.explored, i * 32, 3);
	CHECK(!OwMapSeen(&a.explored, 32, 3) && OwMapSeen(&a.explored, 64, 3));
	CHECK(OwMapSeen(&a.explored, -1, 15) && OwMapSeen(&a.explored, 0, 0));
	CHECK(!OwMapSeen(&a.explored, -1, 14) && !OwMapSeen(&a.explored, -2, 15));
	a.explored.pin_x[2] = -800, a.explored.pin_y[2] = 512;
	a.explored.towns = 1, a.explored.town_x[0] = 99, a.explored.town_y[0] = 110;
	// Ticket 171a: an egg, one that is ridden and one that died.
	a.yoshis.last_id = 9;
	a.yoshis.rec[0] = (OwYoshi){.id = 4, .born = 7, .home_x = -88, .home_y = 104, .x = -1400, .y = 1680, .stage = kYoshiEgg, .color = 1, .name = 31};
	a.yoshis.rec[2] = (OwYoshi){.id = 7, .born = 3, .fed = 2, .hurt = 29990, .home_x = -84, .home_y = 104, .x = 999, .y = 8000, .stage = kYoshiGrown, .place = kYoshiRidden, .owner = 2, .color = 3, .trait = 2, .name = 4, .meals = 3, .wound = 5};
	a.yoshis.rec[3] = (OwYoshi){.id = 9, .home_x = -84, .home_y = 104, .stage = kYoshiDead, .wound = kYoshiHp};
	OwYoshis yoshis = {.rec = {a.yoshis.rec[0], a.yoshis.rec[2], a.yoshis.rec[3]}, .last_id = 9};
	a.yoshis.rec[2].emote = 3, a.yoshis.rec[2].stepped = 77;  // The moment is not saved.
	CHECK(OwTownAdd(&a.towns, -3000, 120, 2) && OwTownAdd(&a.towns, 900, 140, 0));
	// Ticket 190: someone who came, a friend who is asked to, and in their old house someone new nobody died for.
	a.towns.site[0].day = 3, a.towns.site[0].arrivals = 7, a.towns.site[0].level = 2;
	a.towns.site[0].home[1] = (OwResident){.from = -3048, .bed_x = -3010, .bed_y = 119, .door_x = -3012, .floor = 120, .gen = 7, .state = kHomeLived, .home = 1, .count = 5, .bad = 2, .west = -5, .east = 3};
	a.towns.site[0].home[3] = (OwResident){.from = v.left, .gen = 1, .state = kHomeAsked, .home = 2, .count = 3};
	OwTowns towns = a.towns;
	a.jobs.tick = 8333, a.jobs.job[4] = (OwJob){.left = -3048, .from = -3048, .chest_x = -3020, .chest_y = 119, .at = -3020, .gen = 7, .home = 1, .who_home = 1, .job = kJobFarm, .stop = kStopSeeds, .linked = 1};
	a.plans.slot[2][3] = *OwReadyPlan(2), a.plans.site[1] = (OwSite){-3040, 100, *OwReadyPlan(0)};
	a.flow.opening[3] = (OwFlowOpening){130, 1400, 2, 1, 0}, a.flow.count = 2;
	a.flow.cell[0] = (OwFlowCell){-3040, 131, 3, 0}, a.flow.cell[1] = (OwFlowCell){5000, 132, 3, 0};
	const size_t flow_bytes = 2 + 7 * kFlowOpenings + 2 * 7;
	const size_t new_bytes = 1 + kOwQuestBytes + kOwSettleBytes;  // v60+: what follows the work, before the regions.
	a.rules = 1;
	const size_t work_bytes = 4 + 5 + kOwJobBytes + 18 + (3 + 2 * 65) + (3 + 2 * 35 + 8) + 4 + flow_bytes + new_bytes;
	a.towns.site[0].news = kTownCame, a.towns.site[0].news_who = 5;  // News is not saved.
	a.light_day[1] = 1, a.light_day[3] = 0x12345678;
	// Whatever can be placed must come back: one refused tile loses the whole world.
	for (int id = 1; id <= kOwItemIdMax; id++) {
		if (OwItem(id)->kind != kKindBlock) continue;
		OwEdit put = {3, 4, id == kOwItemPipe ? kMatPipe : id}, got[4];
		uint8_t region[64];
		int rx, ry;
		uint32_t count;
		size_t size = OwRegionSerialise(1234, 0, 0, &put, 1, region, sizeof(region));
		CHECK(size && !OwRegionParse(region, size, 1234, &rx, &ry, got, &count) && count == 1 && got[0].tile == put.tile);
	}
	{  // Ticket 239: spikes are a tile without an item, and a set one must load again.
		OwEdit put = {3, 4, kMatSpikes}, got[4];
		uint8_t region[64];
		int rx, ry;
		uint32_t count;
		size_t size = OwRegionSerialise(1234, 0, 0, &put, 1, region, sizeof(region));
		CHECK(size && !OwRegionParse(region, size, 1234, &rx, &ry, got, &count) && count == 1 && got[0].tile == kMatSpikes);
		CHECK(OwPassable(kMatSpikes) && OwMineAs(kMatSpikes) == kMatStone);
	}
	// Walls have regions of their own below the world, and only there; a tile in one is refused.
	for (int id = 1; id < 256; id++)
		for (int ry = 0; ry < 5; ry++) {
			OwEdit put = {3, ry * 256 + 4, id}, got[4];
			uint8_t region[64];
			int rx, at;
			uint32_t count;
			size_t size = OwRegionSerialise(1234, 0, ry, &put, 1, region, sizeof(region));
			const char *why = OwRegionParse(region, size, 1234, &rx, &at, got, &count);
			if (ry >= 2 || (id >= kOwItemStoneWall && id <= kOwItemWindow)) CHECK(!why == ((ry == 2 || ry == 3) && OwItemWall(id)));
		}
	size_t yoshi_bytes = 5 + 3 * kYoshiOldBytes;
	size_t n = OwSaveSerialise(&a, buf, sizeof(buf));
	CHECK(buf[5] == 64);
	CHECK(n == work_bytes + 5 + kOwTownBytes + kOwLightBytes + pipe_bytes + kMapBytes + 5 + 1 + 8 + 4 + 2 + 2 + 2 + 4 + 4 * (67 + 16) + kOwDialogueBytes + kOwClaimBytes + kOwRaidBytes + kOwRefillHeadBytes + 3 * kOwRefillEntryBytes + 4 + kOldChestBytes + mask_bytes + kOwStoryBytes + kOwBedBytes + kOwMarketBytes + 12 + folk_bytes + OwFortSaveBytes(13) + kOwAccBytes + 26 + kSatchelBytes + kWellBytes + 1 + yoshi_bytes + kFarmBytes + 4 + 16 + 4);
	CHECK(OwSaveSerialise(&a, buf, n - 1) == 0);
	CHECK(OwSaveParse(buf, n, 1234, &b) == NULL);
	CHECK(b.rules == 1);
	CHECK(!memcmp(&a.quests, &b.quests, sizeof(a.quests)));
	CHECK(!memcmp(&a.settle, &b.settle, sizeof(a.settle)));
	{  // Ticket 229: an older file has no rules number and loads with 0; one that can't be is refused.
		static uint8_t old[sizeof(buf)];
		size_t behind = 4 + 2 * 8 + 4, at = n - behind - new_bytes;
		memcpy(old, buf, n);
		old[at] = 16;
		SetChecksum(old, n);
		static OwSaveData c;
		CHECK(OwSaveParse(old, n, 1234, &c) != NULL);
		memmove(old + at, old + at + new_bytes, behind);
		old[5] = 59;  // With the flow, which older ones lack.
		size_t cut = DropHouses(old, n - new_bytes, 4 + a.nregions * 8 + 4 + 5 + work_bytes - new_bytes + kOwTownBytes + kOwLightBytes + pipe_bytes + yoshi_bytes + kMapBytes + 1 + kWellBytes + kSatchelBytes + kFarmBytes);
		size_t len = DropTiers(old, cut, v.left);
		SetChecksum(old, len);
		CHECK(!OwSaveParse(old, len, 1234, &c) && !c.rules && !c.pvp && !c.quests.e[2][3].used && !c.folks.rec[0].tier[1] && c.nregions == 2);
		OwSaveFree(&c);
	}
	CHECK(!memcmp(&a.explored, &b.explored, sizeof(a.explored)));
	CHECK(OwArmor(&b.inv[2]) == 7);
	CHECK(!memcmp(&folks, &b.folks, sizeof(folks)));
	CHECK(!memcmp(&yoshis, &b.yoshis, sizeof(yoshis)));
	CHECK(!memcmp(a.forts.place, b.forts.place, sizeof(a.forts.place)));
	CHECK(!memcmp(a.forts.save, b.forts.save, sizeof(a.forts.save)) && !memcmp(a.forts.key, b.forts.key, 4));
	CHECK(a.forts.save[0].finished == 15 && OwFortUseOf(&b.forts, 0, 5) && OwFortUseOf(&b.forts, 0, 4)->closing);
	CHECK(!memcmp(&a.no_build, &b.no_build, sizeof(a.no_build)));
	CHECK(OwMaskHas(&b.no_build, -1, 0) && OwMaskHas(&b.no_build, 32, 511));
	CHECK(!OwMaskHas(&b.no_build, -32, 0) && !OwMaskHas(&b.no_build, 12, 1));
	CHECK(b.inv[2].acc[1] == kOwItemHeavyBoots && !b.inv[2].acc[0] && b.key_clock == 777 && b.last_key == 3);
	CHECK(!b.pipe_x && !b.light_day[0] && b.light_day[1] == 1 && b.light_day[3] == 0x12345678);
	CHECK(b.minis == (0x201 | kOwMiniBigBoo | kOwMiniHouse) && b.rewards[2] == (0x41 | OwStoryReward(kOwHouse)) && !b.rewards[0] && !b.gate_open && !b.bowser_beaten);
	CHECK(b.found == 0x57 && b.beaten == 0x55 && !b.castle_open);
	for (int p = 0; p < 4; p++) CHECK(b.player[p].keys == 0x55);
	CHECK(!memcmp(&a.satchels, &b.satchels, sizeof(a.satchels)));
	CHECK(!memcmp(&wells, &b.wells, sizeof(wells)));
	CHECK(!memcmp(&towns, &b.towns, sizeof(towns)));
	CHECK(b.jobs.tick == 8333 && !memcmp(&a.jobs.job[4], &b.jobs.job[0], sizeof(OwJob)) && !b.jobs.job[1].job);
	CHECK(!memcmp(&a.plans, &b.plans, sizeof(a.plans)));
	CHECK(!memcmp(&a.flow, &b.flow, sizeof(a.flow)));
	CHECK(!memcmp(&a.farm, &b.farm, sizeof(a.farm)));
	CHECK(!memcmp(&a.raids, &b.raids, sizeof(a.raids)));
	CHECK(!memcmp(&a.claims, &b.claims, sizeof(a.claims)));
	CHECK(!memcmp(&a.chests, &b.chests, sizeof(a.chests)));
	CHECK(!memcmp(&a.refill, &b.refill, sizeof(a.refill)));  // Round trip: day, count and the three entries.
	CHECK(!memcmp(&a.beds, &b.beds, sizeof(a.beds)));  // Ticket 133: round trip: both bed points and the other two invalid.
	CHECK(!memcmp(&a.dialogue, &b.dialogue, sizeof(a.dialogue)));
	CHECK(b.player[1].zone == 3 && b.player[1].lives == 4 && b.player[1].x0 == -1024 && b.player[1].y == 234);
	CHECK(b.player[1].coins == 0x87654321u && b.player[3].coins == 100);
	CHECK(b.seed == 1234 && b.window_x0 == -999936 && b.window_y0 == 105 && b.xpos == 300 && b.ypos == 0x1c0 && b.clock == 30000);
	CHECK(b.inv[0].item[0] == 2 && b.inv[0].count[0] == 99 && b.inv[0].selected == 3 && b.inv[3].count[31] == 7 && !b.inv[1].open && !b.inv[1].cursor);
	CHECK(b.inv[0].equip == kOwItemFlower && b.hp[0] == 0 && b.hp[1] == 13 && b.hp[2] == kOwMaxHp && b.hp[3] == 0);
	CHECK(!memcmp(a.hp_max, b.hp_max, sizeof(a.hp_max)));
	CHECK(b.nregions == 2 && b.regions[0][0] == -3 && b.regions[0][1] == 1 && b.regions[1][0] == 3900);
	uint8_t again[sizeof(buf)];
	CHECK(OwSaveSerialise(&b, again, sizeof(again)) == n && !memcmp(buf, again, n));  // Same data, same bytes.
	OwSaveFree(&b);
	a.dialogue.player[1] = (OwTalk){9, kOwTraitLine, kPageLost};  // A second page to come.
	a.dialogue.player[2] = (OwTalk){123, kOwFortLine, 7};
	CHECK(OwSaveSerialise(&a, buf, sizeof(buf)) == n);
	CHECK(OwSaveParse(buf, n, 1234, &b) == NULL);
	CHECK(!memcmp(&a.dialogue, &b.dialogue, sizeof(a.dialogue)));
	OwSaveFree(&b);
	a.dialogue.player[1] = (OwTalk){0};
	a.dialogue.player[2] = (OwTalk){123, kOwSell, 17};
	CHECK(OwSaveSerialise(&a, buf, sizeof(buf)) == n);
	size_t start = 28 + 4 * 67;
	size_t tail = 4 + a.nregions * 8 + 4 + 5 + work_bytes;  // 5: no haunted homes, up to v38. Work: up to v40.
	// Ticket 088c: empty and haunted homes, in the middle of a night too; damaged ones are refused.
	{
		OwSaveData h = a;
		h.towns.haunts.day = 77;
		h.towns.haunts.rec[0] = (OwHaunt){.left = v.left, .x = v.left + 5, .y = 119, .since = 3, .night = 78, .west = 0, .east = 9, .up = -4, .down = 0, .home = 2, .state = kHauntHaunted, .ghosts = 3, .beaten = 5, .helpers = 9};
		h.towns.haunts.rec[1] = (OwHaunt){.left = -900, .x = -850, .y = 100, .since = 76, .west = -24, .east = 24, .up = -12, .down = 12, .home = kHauntTownHome, .state = kHauntEmpty};
		size_t hn = OwSaveSerialise(&h, again, sizeof(again));
		CHECK(hn == n + 2 * kOwHauntBytes && !OwSaveParse(again, hn, 1234, &b) && !memcmp(&h.towns.haunts, &b.towns.haunts, sizeof(b.towns.haunts)));
		OwSaveFree(&b);
		static const struct { uint8_t at, value; } bad[] = {{20, 25}, {21, 25}, {22, 13}, {23, 13}, {24, 5}, {25, 0}, {25, 5}, {26, 1}, {26, 4}, {27, 8}, {3, 0x40}, {7, 0x40}, {10, 9}};
		for (int i = 0; i < (int)(sizeof(bad) / sizeof(*bad)); i++) {
			uint8_t *at = again + hn - (tail - 5) - 2 * kOwHauntBytes + bad[i].at, was = *at;
			*at = bad[i].value;
			SetChecksum(again, hn);
			CHECK(OwSaveParse(again, hn, 1234, &b) != NULL);
			*at = was;
		}
		again[hn - (tail - 5) - 2 * kOwHauntBytes - 1] = kHauntMax + 1;
		SetChecksum(again, hn);
		CHECK(OwSaveParse(again, hn, 1234, &b) != NULL);
	}
	static uint8_t v24[sizeof(buf)], v16[sizeof(buf)];
	size_t n24 = n;
	memcpy(v24, buf, n);
	// Ticket 089a: the gate as the last boss, his reward and the travel pipe, which nobody has before the seventh key.
	for (int bad = 0; bad < 3; bad++) {
		OwSaveData open = a;
		open.found = open.beaten = kOwAllKeys, open.castle_open = 1, open.gate_open = bad != 1, open.last_key = kOwCastle, open.pipe_x = -2131, open.rewards[0] = 0x1ff, open.bowser_beaten = 1;
		if (bad == 2) open.beaten = 0x3f, open.castle_open = open.gate_open = 0, open.last_key = 1, open.rewards[0] = 0;
		for (int i = 0; i < 4; i++) open.player[i].keys = open.beaten;
		CHECK(OwSaveSerialise(&open, again, sizeof(again)) == n);
		const char *why = OwSaveParse(again, n, 1234, &b);
		CHECK((why == NULL) == !bad);
		if (!bad) CHECK(b.gate_open && b.last_key == kOwCastle && b.pipe_x == -2131 && b.rewards[0] == 0x1ff && b.bowser_beaten);
		if (!bad) OwSaveFree(&b);
	}
	// Too many towns, a founder there can't be, a row outside the world and two claims that overlap are refused.
	for (int bad = 0; bad < 10; bad++) {
		memcpy(again, buf, n);
		uint8_t *t = again + n - tail - kOwTownBytes;
		if (!bad) t[0] = kTownMax + 1;
		else if (bad == 1) t[1 + 8] = kOwPlayers;
		else if (bad == 2) t[1 + 6] = 1;
		else if (bad == 3) memcpy(t + 1 + kOwSiteBytes, t + 1, 4);
		else if (bad == 4) t[1 + 15] = 4;  // A level, a state, a home, a bed far away and a walk through walls that can't be.
		else if (bad == 5) t[1 + 16 + kOwHomeBytes + 18] = 3;
		else if (bad == 6) t[1 + 16 + kOwHomeBytes + 19] = 5;
		else if (bad == 7) t[1 + 16 + kOwHomeBytes + 6] ^= 1;
		else if (bad == 8) t[1 + 16 + kOwHomeBytes + 23] = kTownWalk + 1;
		else t[1 + 16 + kOwHomeBytes + 12] = 0, t[1 + 16 + kOwHomeBytes + 13] = 9;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	// A job, a home and a chest there can't be, a job too many, a plan too wide or high and blocks that are none are refused.
	for (int bad = 0; bad < 8; bad++) {
		memcpy(again, buf, n);
		uint8_t *j = again + n - tail + 5 + 4;
		j[bad == 0 ? 5 + 18 : bad == 1 ? 5 + 16 : bad == 2 ? 5 + 10 : bad == 3 ? 4 : 5 + kOwJobBytes + 11 + (bad == 4 ? 0 : bad == 5 ? 1 : bad == 6 ? 4 : 3 + 65)] ^= bad < 4 ? 9 : 112;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	{  // v63 had three ghost houses, and their "found" bits from 1 << 4.
		n = DropHouses(buf, n, tail + kOwTownBytes + kOwLightBytes + pipe_bytes + yoshi_bytes + kMapBytes + 1 + kWellBytes + kSatchelBytes + kFarmBytes);
		buf[5] = 63;
		SetChecksum(buf, n);
		CHECK(!OwSaveParse(buf, n, 1234, &b) && b.forts.place[kFortStory + 2] == 1200 && !b.forts.place[kFortStory + 3]);
		CHECK(b.minis == (kOwMiniReznor | kOwMiniBigBoo | kOwMiniHouse << 2));  // Its bit 6 was "found" for the third house.
		OwSaveFree(&b);
		buf[5] = 44;
	}
	// v44: no rules, quests, settlers, tiers or flow, and bags of 33.
	const size_t late = flow_bytes + new_bytes;
	memmove(buf + n - 24 - late, buf + n - 24, 24);
	n -= late, tail -= late;
	uint32_t left_work = (uint32_t)(work_bytes - late - 4);
	for (int i = 0; i < 4; i++) buf[n - tail + 5 + i] = (uint8_t)(left_work >> (8 * i));
	n = DropTiers(buf, n, v.left);
	folk_bytes -= 8;
	for (int i = 0; i < 2; i++) memset(a.folks.rec[i].tier, 0, 4), memset(folks.rec[i].tier, 0, 4);
	n = ToV44(buf, n, tail + kOwTownBytes + kOwLightBytes + pipe_bytes + yoshi_bytes + kMapBytes + 1 + kWellBytes);
	CHECK(!OwSaveParse(buf, n, 1234, &b) && !memcmp(&a.satchels, &b.satchels, sizeof(a.satchels)));
	OwSaveFree(&b);
	// v40 has nobody at work.
	memmove(buf + n - tail + 5, buf + n - tail + 5 + (work_bytes - late), tail - 5 - (work_bytes - late));
	n -= (work_bytes - late), tail -= (work_bytes - late);
	buf[5] = 40;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b) && !memcmp(&towns, &b.towns, sizeof(towns)) && !b.jobs.job[0].job && b.nregions == 2);
	CHECK(b.hp_max[0] == kOwMaxHp && b.hp_max[1] == kOwMaxHp && b.hp_max[3] == kOwMaxHp);  // Ticket 216.
	OwSaveFree(&b);
	// v38 has no list of empty homes: those in it that are empty for long stay as they are. v39 was never merged.
	memmove(buf + n - tail, buf + n - tail + 5, tail - 5);
	n -= 5, tail -= 5;
	for (int version = 39; version >= 38; version--) {
		buf[5] = version;
		SetChecksum(buf, n);
		CHECK(!OwSaveParse(buf, n, 1234, &b) == (version == 38));
	}
	CHECK(!memcmp(&towns, &b.towns, sizeof(towns)) && b.forts.save[kFortHouse].finished == a.forts.save[kFortHouse].finished);
	OwSaveFree(&b);
	// v37 has no ghost houses: they are still to be placed, and the strongholds are as they were.
	size_t behind = tail + kOwTownBytes + kOwLightBytes + pipe_bytes + yoshi_bytes + kMapBytes + 1 + kWellBytes + kOldSatchelBytes + kFarmBytes;
	enum { kNew = 3 };  // Since v64 gone already.
	memmove(buf + n - behind - 2 * kNew, buf + n - behind, behind);
	n -= 2 * kNew, behind += 2 * kFortStory + kOwAccBytes + kFortUses * 32 + 4;
	memmove(buf + n - behind - 8 * kNew, buf + n - behind, behind);
	n -= 8 * kNew;
	buf[5] = 37;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.forts.save[kFortHouse].finished && !b.forts.place[kFortHouse] && !b.forts.place[kFortMax - 1] && b.forts.place[1] == 1200);
	CHECK(!memcmp(a.forts.save, b.forts.save, kFortStory * sizeof(OwFortSave)) && !memcmp(a.forts.key, b.forts.key, 4) && OwFortUseOf(&b.forts, 0, 5));
	CHECK(!memcmp(&towns, &b.towns, sizeof(towns)) && b.nregions == 2);
	OwSaveFree(&b);
	memset(&a.forts.save[kFortHouse], 0, sizeof(OwFortSave));  // For the older versions below.
	// v35 has no towns, and no walls, so no regions below the world.
	// v36 has the towns without their people.
	for (int version = 36; version >= 35; version--) {
		if (version == 36) {
			uint8_t *t = buf + n - tail - kOwTownBytes;
			for (int i = 0; i < kTownMax; i++) memmove(t + 1 + 9 * i, t + 1 + kOwSiteBytes * i, 9);
			memmove(t + 1 + 9 * kTownMax, buf + n - tail, tail);
			n -= (kOwSiteBytes - 9) * kTownMax;
		}
		if (version == 35) {
			memmove(buf + n - tail - (1 + 9 * kTownMax), buf + n - tail, tail);
			n -= 1 + 9 * kTownMax;
		}
		memcpy(again, buf, n);
		again[5] = version;
		SetChecksum(again, n);
		CHECK(!OwSaveParse(again, n, 1234, &b) && b.pipe_x == a.pipe_x && b.towns.count == (version == 36 ? 2 : 0));
		if (version == 36) CHECK(b.towns.site[1].x == 900 && b.towns.site[0].founder == 2 && b.towns.site[0].level == 1 && !b.towns.site[0].home[1].state && b.towns.site[0].day == 30000 / kOwDayFrames);
		OwSaveFree(&b);
		again[n - 8] = 3;
		SetChecksum(again, n);
		CHECK((OwSaveParse(again, n, 1234, &b) != NULL) == (version == 35));
		OwSaveFree(&b);
	}
	// v34 lacks the castle's pipe and the days of the last light.
	memmove(buf + n - tail - kOwLightBytes, buf + n - tail, tail);
	n -= kOwLightBytes;
	buf[5] = 34;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.pipe_x && !b.light_day[1] && !memcmp(&yoshis, &b.yoshis, sizeof(yoshis)) && b.wells.pipes && b.nregions == 2);
	OwSaveFree(&b);
	// v33 lacks the travel pipes; two in one place are refused.
	memcpy(again, buf, n);
	memcpy(again + n - tail - kPipeBytes, again + n - tail - 2 * kPipeBytes, kPipeBytes);
	SetChecksum(again, n);
	CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	memmove(buf + n - tail - pipe_bytes, buf + n - tail, tail);
	n -= pipe_bytes;
	buf[5] = 33;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.wells.pipes && b.wells.count == 2 && !memcmp(&yoshis, &b.yoshis, sizeof(yoshis)));
	OwSaveFree(&b);
	memset(a.wells.pipe, 0, sizeof(a.wells.pipe)), a.wells.pipes = 0;  // For the older versions below.
	// Two of one Yoshi, a stage that does not exist and a dead one that came back are refused.
	for (int bad = 0; bad < 3; bad++) {
		memcpy(again, buf, n);
		uint8_t *y = again + n - tail - yoshi_bytes + 5;
		if (!bad) y[0] = 7;
		else y[2 * kYoshiOldBytes + 32] = bad == 1 ? 9 : kYoshiBaby;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	// v32 lacks the Yoshis.
	memmove(buf + n - tail - yoshi_bytes, buf + n - tail, tail);
	n -= yoshi_bytes;
	buf[5] = 32;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.yoshis.last_id && !b.yoshis.rec[0].stage && b.last_key == a.last_key && !memcmp(&a.wells, &b.wells, sizeof(a.wells)) && b.nregions == 2);
	CHECK(!memcmp(&a.explored, &b.explored, sizeof(a.explored)));
	// v27 lacks the map too.
	memmove(buf + n - tail - kMapBytes, buf + n - tail, tail);
	n -= kMapBytes;
	buf[5] = 27;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!OwMapSeen(&b.explored, -1, 15) && !b.explored.pin_y[2] && !b.explored.towns);
	OwSaveFree(&b);
	// Version 25 had no last-key byte.
	memmove(buf + n - tail - 1, buf + n - tail, tail);
	n--;
	buf[5] = 25;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(b.last_key == 7 && b.key_clock == 777);
	OwSaveFree(&b);
	// Even a valid checksum cannot make an oversized or duplicate list valid.
	for (int bad = 0; bad < 2; bad++) {
		memcpy(again, buf, n);
		uint8_t *w = again + n - tail - kWellBytes;
		if (bad) memcpy(w + 8, w + 4, 4);
		else w[0] = kWellMax + 1;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	memmove(buf + n - tail - kWellBytes, buf + n - tail, tail);
	n -= kWellBytes;
	buf[5] = 24;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.wells.count && b.farm.meals[3].eating == 32 && b.nregions == 2);
	OwSaveFree(&b);
	// A valid checksum cannot make an oversized list or illegal stack safe.
	for (int bad = 0; bad < 3; bad++) {
		memcpy(again, buf, n);
		uint8_t *bags = again + n - tail - kOldSatchelBytes;
		if (!bad) bags[1] = kSatchelMax + 1;
		else if (bad == 1) bags[2 + 12] = kOwItemKey1;
		else bags[2 + 12 + kSatchelSlotsOld] = 100;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	// v23 lacks satchels.
	memmove(buf + n - tail - kOldSatchelBytes, buf + n - tail, tail);
	n -= kOldSatchelBytes;
	buf[5] = 23;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.satchels.used && b.farm.meals[3].eating == 32);
	OwSaveFree(&b);
	// v22 lacks the plots and the meals.
	memmove(buf + n - tail - kFarmBytes, buf + n - tail, tail);
	n -= kFarmBytes;
	buf[5] = 22;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.farm.plots[255].flags && !b.farm.meals[3].eating && b.key_clock == 777 && b.nregions == 2);
	OwSaveFree(&b);
	// A place must be one of the candidates, and only a stronghold that exists has one.
	for (int bad = 0; bad < 2; bad++) {
		memcpy(again, buf, n);
		again[n - tail - 2 * kFortStory + (bad ? 2 * kFortStory - 1 : 1)] = 5;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	// v21 lacks the places: the first stronghold keeps the one it had, the second is still to be placed.
	memmove(buf + n - tail - 2 * kFortStory, buf + n - tail, tail);
	n -= 2 * kFortStory;
	buf[5] = 21;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(b.forts.place[0] == OwFortChoose(1234, 0, NULL, false) && !b.forts.place[1] && b.inv[2].acc[1] == kOwItemHeavyBoots && b.key_clock == 777 && b.nregions == 2);
	OwSaveFree(&b);
	// Accessories must be accessories, and not two of a kind.
	for (int bad = 0; bad < 2; bad++) {
		memcpy(again, buf, n);
		again[n - tail - kOwAccBytes + 4] = bad ? kOwItemHeavyBoots : 80;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	// v20 lacks the accessories and the time of the last key.
	memmove(buf + n - tail - kOwAccBytes, buf + n - tail, tail);
	n -= kOwAccBytes;
	buf[5] = 20;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.inv[2].acc[1] && !b.key_clock && b.inv[2].helm == 80 && !memcmp(&a.forts.save, &b.forts.save, sizeof(a.forts.save)) && b.nregions == 2);
	OwSaveFree(&b);
	// v19 lacks the strongholds.
	memmove(buf + n - tail - OwFortSaveBytes(kFortStory), buf + n - tail, tail);
	n -= OwFortSaveBytes(kFortStory);
	buf[5] = 19;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(b.folks.villages == 1 && !b.forts.save[0].finished && !b.forts.key[2] && b.nregions == 2);
	OwSaveFree(&b);
	// v18 is the same file without the villagers. The older layouts below are cut from it in turn.
	memmove(buf + n - tail - folk_bytes, buf + n - tail, tail);
	n -= folk_bytes;
	buf[5] = 18;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.folks.villages && !b.folks.rec[0].used && !memcmp(&a.beds, &b.beds, sizeof(a.beds)) && b.nregions == 2);
	OwSaveFree(&b);
	// A reward needs its beaten boss, and Bowser needs his gate open.
	for (int bad = 0; bad < 2; bad++) {
		memcpy(again, buf, n);
		again[n - tail - 12 + (bad ? 1 : 4)] = bad ? 1 : 2;
		SetChecksum(again, n);
		CHECK(OwSaveParse(again, n, 1234, &b) != NULL);
	}
	// v17 lacks the gate, Bowser, mini-boss and reward bits. The older layouts below are cut from it.
	memmove(buf + n - tail - 12, buf + n - tail, tail);
	n -= 12;
	buf[5] = 17;
	SetChecksum(buf, n);
	CHECK(OwSaveParse(buf, n, 1234, &b) == NULL);
	CHECK(!b.minis && !b.rewards[2] && b.beaten == 0x55 && !memcmp(&a.beds, &b.beds, sizeof(a.beds)) && b.nregions == 2);
	OwSaveFree(&b);
	// Strip only the v17 extension to recover a v16 fixture.
	memmove(buf + n - tail - kOwMarketBytes, buf + n - tail, tail);
	n -= kOwMarketBytes;
	buf[5] = 16;
	SetChecksum(buf, n);
	CHECK(!OwSaveParse(buf, n, 1234, &b));
	CHECK(!b.dialogue.used && !b.inv[2].helm && !b.inv[2].vest);
	CHECK(!memcmp(a.inv[2].item, b.inv[2].item, kOwSlots));
	CHECK(!memcmp(a.inv[2].count, b.inv[2].count, kOwSlots));
	CHECK(!memcmp(&a.chests, &b.chests, sizeof(a.chests)) && b.player[2].keys == a.beaten);
	CHECK(b.nregions == 2);
	OwSaveFree(&b);
	a.dialogue.used = 0;
	memset(a.dialogue.purse, 0, sizeof(a.dialogue.purse));
	size_t n16 = n;
	memcpy(v16, buf, n);
	// Versions 5-10 end with the region list immediately after their fixed records.
	for (int version = 5; version <= 10; version++) {
		size_t stride = version == 5 ? 0 : version == 6 ? 12 : 16;
		size_t mid = (version >= 8 ? kOwDialogueBytes : 0) + (version >= 9 ? kOwClaimBytes : 0) +
		             (version >= 10 ? kOwRaidBytes : 0);
		size_t len = start + 4 * stride + mid + tail;
		again[5] = version;
		for (int i = 0; i < 4; i++)
			memcpy(again + start + stride * i, v16 + start + 16 * i, stride);
		memcpy(again + start + 4 * stride, v16 + start + 64, mid);
		memcpy(again + len - tail, v16 + n16 - tail, tail);
		SetChecksum(again, len);
		CHECK(OwSaveParse(again, len, 1234, &b) == NULL);
		CHECK(b.nregions == 2 && !memcmp(b.regions, regs, sizeof(regs)));
		CHECK(b.player[1].x0 == (version >= 6 ? -1024 : 0) && b.player[1].y == (version >= 6 ? 234 : 0));
		CHECK(!b.chests.used);
		CHECK(b.raids.sites[1].night == (version == 10 ? 4 : 0));
		CHECK(b.claims.house[2] == (version >= 9 ? a.claims.house[2] : 0));
		if (version >= 8) CHECK(!memcmp(&a.dialogue, &b.dialogue, sizeof(a.dialogue)));
		else CHECK(!b.dialogue.player[2].line && !b.dialogue.next && !b.dialogue.count[0]);
		for (int i = 0; i < 4; i++) CHECK(b.player[i].coins == (version < 7 ? 0 : a.player[i].coins));
		CHECK(!b.refill.count && !b.refill.day);  // Ticket 132: an older save loads with an empty refill table.
		for (int i = 0; i < 4; i++) CHECK(!b.beds.valid[i] && !b.beds.x[i] && !b.beds.y[i]);  // Ticket 133: an older save loads with no bed points.
		OwSaveFree(&b);
	}
	// Reconstruct v14 and v13 without the no-build mask.
	size_t story = n16 - tail - kOwBedBytes - kOwStoryBytes;
	memcpy(again, v16, story - mask_bytes);
	again[5] = 16;
	size_t part = story - mask_bytes;
	again[part] = 128, again[part + 1] = 1;
	memset(again + part + 2, 0xff, kOwPartBytes);
	memcpy(again + part + 2 + kOwPartBytes, v16 + part + 2, n16 - part - 2);
	SetChecksum(again, n16 + kOwPartBytes);
	CHECK(!OwSaveParse(again, n16 + kOwPartBytes, 1234, &b));
	CHECK(b.no_build.count == a.no_build.count && b.found == a.found && !b.forts.save[0].finished);
	OwSaveFree(&b);
	// v15 has the mask but no puzzle header.
	size_t skip = 2;
	again[5] = 15;
	memcpy(again + story - mask_bytes, v16 + story - mask_bytes + skip, n16 - story + mask_bytes - skip);
	SetChecksum(again, n16 - skip);
	CHECK(!OwSaveParse(again, n16 - skip, 1234, &b));
	CHECK(b.no_build.count == a.no_build.count);
	OwSaveFree(&b);
	again[5] = 14;
	memcpy(again + story - mask_bytes, v16 + story, kOwStoryBytes + kOwBedBytes + tail);
	SetChecksum(again, n16 - mask_bytes);
	CHECK(!OwSaveParse(again, n16 - mask_bytes, 1234, &b));
	CHECK(!b.no_build.count && b.found == a.found);
	OwSaveFree(&b);
	again[5] = 13;
	memcpy(again + story - mask_bytes, v16 + story + kOwStoryBytes, kOwBedBytes + tail);
	SetChecksum(again, n16 - mask_bytes - kOwStoryBytes);
	CHECK(!OwSaveParse(again, n16 - mask_bytes - kOwStoryBytes, 1234, &b));
	CHECK(!b.found && !b.beaten && !b.castle_open);
	for (int p = 0; p < 4; p++) CHECK(!b.player[p].keys);
	CHECK(!memcmp(&a.beds, &b.beds, sizeof(a.beds)) && b.nregions == 2);
	OwSaveFree(&b);
	// v11 wrote refills or chests. Both v12 layouts wrote refills, then chests or beds.
	for (int version = 11; version <= 12; version++) {
		for (int chest = 0; chest <= 1; chest++) {
			size_t tables = start + 4 * 16 + kOwDialogueBytes + kOwClaimBytes + kOwRaidBytes;
			size_t refill = kOwRefillHeadBytes + 3 * kOwRefillEntryBytes;
			size_t len = tables;
			memcpy(again, v16, tables);
			again[5] = version;
			if (version == 12 || !chest) {
				memcpy(again + len, v16 + tables, refill);
				len += refill;
			}
			if (chest) {
				memcpy(again + len, v16 + tables + refill, 4 + kOldChestBytes);
				len += 4 + kOldChestBytes;
			} else if (version == 12) {
				memcpy(again + len, v16 + n16 - tail - kOwBedBytes, kOwBedBytes);
				again[len + kOwBedEntryBytes + 4] = 16;  // Ticket 133 saved a window-relative floor.
				len += kOwBedBytes;
			}
			memcpy(again + len, v16 + n16 - tail, tail);
			len += tail;
			SetChecksum(again, len);
			CHECK(OwSaveParse(again, len, 1234, &b) == NULL);
			CHECK(b.nregions == 2 && !memcmp(b.regions, regs, sizeof(regs)));
			CHECK(chest ? !memcmp(&a.chests, &b.chests, sizeof(a.chests)) : !b.chests.used);
			CHECK(version == 11 && chest ? !b.refill.count && !b.refill.day : !memcmp(&a.refill, &b.refill, sizeof(a.refill)));
			if (version == 12 && !chest) CHECK(!memcmp(&a.beds, &b.beds, sizeof(a.beds)));
			else for (int i = 0; i < 4; i++) CHECK(!b.beds.valid[i]);
			OwSaveFree(&b);
		}
	}
	memcpy(buf, v24, n24), n = n24;
	// Rejections: wrong seed, every truncation, trailing byte, any single flipped byte, empty.
	CHECK(OwSaveParse(buf, n, 99, &b) != NULL);
	for (size_t i = 0; i < n; i++) CHECK(OwSaveParse(buf, i, 1234, &b) != NULL);
	CHECK(OwSaveParse(buf, n + 1, 1234, &b) != NULL);
	for (size_t i = 0; i < n; i++) { buf[i] ^= 0x40; CHECK(OwSaveParse(buf, n, 1234, &b) != NULL); buf[i] ^= 0x40; }
	CHECK(OwSaveParse(NULL, 0, 1234, &b) != NULL);
	// Versions 1-3 are refused with their own reason, the next version is unknown; a window row past the world's last is refused.
	{
		uint8_t old[sizeof(buf)];
		memcpy(old, buf, n);
		for (int v = 1; v <= 3; v++) {
			old[5] = (uint8_t)v;
			const char *why = OwSaveParse(old, n, 1234, &b);
			CHECK(why && strstr(why, "older version"));
		}
		old[5] = kOwSaveVersion + 1;
		CHECK(OwSaveParse(old, n, 1234, &b) && strstr(OwSaveParse(old, n, 1234, &b), "unknown"));
		a.window_y0 = 600;
		n = OwSaveSerialise(&a, buf, sizeof(buf));
		CHECK(OwSaveParse(buf, n, 1234, &b) != NULL);
		a.window_y0 = 105;
		a.window_x0 = 100;  // Not a multiple of the re-base step.
		n = OwSaveSerialise(&a, buf, sizeof(buf));
		CHECK(OwSaveParse(buf, n, 1234, &b) != NULL);
	}
	// A region file: round trip with negative and far coordinates, sorted, the largest fits kOwRegionFileMax.
	{
		int rx = -3906, ry = 1, rx2, ry2;
		uint32_t m = 0, c;
		for (int x = 0; x < 256; x++)
			for (int y = 0; y < 256; y += 1 + (x & 1))
				ed[m++] = (OwEdit){ rx * 256 + x, ry * 256 + y, (uint8_t)((x + y) % 15), { 0, 0, 0 } };
		ed[0].tile = kMatCoinBlock;
		ed[1].tile = kMatUsedBlock;
		ed[2].tile = kMatCoal;
		ed[3].tile = kMatCastleStone;
		ed[4].tile = kOwTorch;
		ed[100].tile = kMatWater;  // A turned valve.
		for (int id = kMatBench; id <= kMatGlass; id++)
			ed[5 + id - kMatBench].tile = id;
		size_t rn = OwRegionSerialise(1234, rx, ry, ed, m, big, sizeof(big));
		CHECK(rn == 26 + (size_t)m * 3 + 4);
		CHECK(OwRegionParse(big, rn, 1234, &rx2, &ry2, back, &c) == NULL && rx2 == rx && ry2 == ry && c == m && !memcmp(ed, back, m * sizeof(OwEdit)));
		CHECK(OwRegionParse(big, rn, 5, &rx2, &ry2, back, &c) != NULL);
		for (size_t i = 0; i < rn; i += 997) { big[i] ^= 1; CHECK(OwRegionParse(big, rn, 1234, &rx2, &ry2, back, &c) != NULL); big[i] ^= 1; }
		CHECK(OwRegionParse(big, rn - 1, 1234, &rx2, &ry2, back, &c) != NULL);
		// The full region (every tile) is the file size bound.
		ed[0].tile = 64;
		ed[1].tile = 65;
		ed[2].tile = kMatRope;
		rn = OwRegionSerialise(1234, rx, ry, ed, 3, big, sizeof(big));
		CHECK(!OwRegionParse(big, rn, 1234, &rx2, &ry2, back, &c));
		CHECK(back[0].tile == kMatPlant && back[1].tile == kMatBush && back[2].tile == kMatRope);
		for (m = 0; m < kOwRegionMaxEdits; m++)
			ed[m] = (OwEdit){ 256 + (int)(m >> 8), (int)(m & 255), (uint8_t)(m % 16), { 0, 0, 0 } };
		rn = OwRegionSerialise(1234, 1, 0, ed, m, big, sizeof(big));
		CHECK(rn == kOwRegionFileMax && OwRegionParse(big, rn, 1234, &rx2, &ry2, back, &c) == NULL && c == kOwRegionMaxEdits);
	}
	// A bundle: world.dat plus two regions loads into a store; the edits are there and a damaged piece is refused.
	{
		static uint8_t bundle[1 << 16], r1[4096], r2[4096];
		static OwWorldEdits s;
		a.window_x0 = 0, a.window_y0 = 105;
		regs[0][1] = 0;  // First piece is region (-3, 0).
		n = OwSaveSerialise(&a, buf, sizeof(buf));
		OwEdit e1[2] = { { -768, 10, 3, { 0, 0, 0 } }, { -768, 11, 4, { 0, 0, 0 } } }, e2[1] = { { 3900 * 256 + 255, 255, 13, { 0, 0, 0 } } };
		size_t n1 = OwRegionSerialise(1234, -3, 0, e1, 2, r1, sizeof(r1)), n2 = OwRegionSerialise(1234, 3900, 0, e2, 1, r2, sizeof(r2));
		size_t used = OwBundleStart(bundle);
		used = OwBundleAdd(bundle, used, buf, n), used = OwBundleAdd(bundle, used, r1, n1), used = OwBundleAdd(bundle, used, r2, n2);
		CHECK(OwBundleParse(bundle, used, 1234, &b, &s) == NULL && s.count == 3);
		uint8_t t;
		CHECK(OwStoreFind(&s, -768, 11, &t) && t == 4 && OwStoreFind(&s, 3900 * 256 + 255, 255, &t) && t == 13 && !OwStoreFind(&s, 0, 0, &t));
		OwSaveFree(&b), OwStoreFree(&s);
		for (size_t cut = 0; cut < used; cut++) {
			CHECK(OwBundleParse(bundle, cut, 1234, &b, &s) != NULL);
			OwStoreFree(&s);
		}
		bundle[used - 6] ^= 1;
		CHECK(OwBundleParse(bundle, used, 1234, &b, &s) != NULL);
		OwStoreFree(&s);
	}
	// Version 4 (one file, u16 columns) converts: parsed with its edits.
	{
		uint8_t v4[5 + 1 + 8 + 8 + 4 + 4 * 67 + 4 + 2 * 5 + 4] = { 0 };
		memcpy(v4, "SMWOW", 5), v4[5] = 4, v4[6] = 0xd2, v4[7] = 4;  // Seed 1234.
		v4[14] = 0x00, v4[15] = 0x01;  // window_x0 256
		v4[16] = 105;
		size_t at = 5 + 1 + 8 + 8 + 4 + 4 * 67;
		v4[at] = 2;
		uint8_t *p = v4 + at + 4;
		p[0] = 5, p[2] = 10, p[4] = 1, p[5] = 5, p[7] = 11, p[9] = 3;
		uint32_t h = 2166136261u;
		for (size_t i = 0; i < sizeof(v4) - 4; i++) h = (h ^ v4[i]) * 16777619u;
		for (int i = 0; i < 4; i++) v4[sizeof(v4) - 4 + i] = (uint8_t)(h >> 8 * i);
		static OwEdit e[kOwV4MaxEdits];
		uint32_t c = 0;
		CHECK(OwSaveParseV4(v4, sizeof(v4), 1234, &b, e, &c) == NULL && c == 2 && b.window_x0 == 256 && e[1].y == 11 && e[1].tile == 3);
		CHECK(OwSaveParse(v4, sizeof(v4), 1234, &b) != NULL);
	}
	EightSites();
	EightPlayers();
	ChestWidths();
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
