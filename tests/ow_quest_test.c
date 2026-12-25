#include "test.h"
#include <string.h>
#include "ow_items.h"
#include "ow_npc.h"
#include "ow_quest.h"
#include "ow_spawn.h"

int main(void) {
	for (int role = 0; role < kNpcRoles; role++)
		for (int tier = 1; tier <= 4; tier++)
			for (uint32_t who = 0; who < 200; who++) {
				OwQuest q = OwQuestFor(1234, who, role, tier), r = OwQuestFor(1234, who, role, tier);
				CHECK(!memcmp(&q, &r, sizeof(q)) && q.n > 0 && q.kind <= kQuestKeys);
				if (q.kind == kQuestDefeat) CHECK(OwEnemyBySprite(q.what) && OwQuestCounts(q, q.what));
				if (q.kind == kQuestBring) CHECK(OwItem(q.what)->kind != kKindNone && q.n <= OwItem(q.what)->max_stack);
				char text[64];
				CHECK(OwQuestText(q, text, sizeof(text)) <= 24 && text[0]);
				CHECK(OwQuestShort(q, 99, text, sizeof(text)) <= 24);
				if (role == kNpcGuide) CHECK(q.kind == kQuestDefeat || q.what == 23 || q.what == 3);
				if (role == kNpcSmith && tier == 1) CHECK((q.kind == kQuestBring && q.what == 32) || (q.kind == kQuestDefeat && q.what == kOwSprKoopaGreen));
				if (tier < 3) CHECK(q.kind == kQuestDefeat || q.kind == kQuestBring);
				else if (role != kNpcGuide) CHECK(q.kind == kQuestHouse || q.kind == kQuestKeys);
			}
	OwQuest g = {kQuestDefeat, kOwSprGoomba, 10};
	CHECK(OwQuestCounts(g, kOwSprParaGoomba) && !OwQuestCounts(g, kOwSprKoopaRed));
	char text[32];
	OwQuestShort(g, 4, text, sizeof(text));
	CHECK(!strcmp(text, "GOOMBAS 4/10"));
	{  // Ticket 231: the log.
		static OwQuestLog log;
		static OwFolks folks;
		CHECK(OwQuestTake(&log, 1, -300, 2, kNpcTrader, 1, 0) && !OwQuestTake(&log, 1, -300, 2, kNpcTrader, 1, 0));
		CHECK(OwQuestTake(&log, 0, -300, 2, kNpcTrader, 1, 0) && !OwQuestFind(&log, 2, -300, 2));
		for (int i = 0; i < 3; i++) CHECK(OwQuestTake(&log, 1, 500, i, kNpcSmith, 2, 33));
		CHECK(!OwQuestTake(&log, 1, 500, 4, kNpcSmith, 2, 0));
		OwQuestDrop(OwQuestFind(&log, 1, 500, 1));
		CHECK(!OwQuestFind(&log, 1, 500, 1) && OwQuestTake(&log, 1, 500, 4, kNpcSmith, 2, 0));
		// Every defeat quest there is counts up to what is wanted, and says so once.
		int defeats = 0;
		for (int32_t left = 0; left < 4000; left += 100) {
			memset(&log, 0, sizeof(log));
			OwQuestTake(&log, 3, left, 0, kNpcTrader, 1, 0);
			OwQuest q = OwQuestOf(1234, &log.e[3][0]);
			if (q.kind != kQuestDefeat) continue;
			defeats++;
			for (int i = 1; i <= q.n; i++) CHECK(OwQuestDefeat(&log, 1234, 3, q.what) == (i == q.n ? 1u : 0u));
			CHECK(!OwQuestDefeat(&log, 1234, 3, q.what) && log.e[3][0].count == q.n && !OwQuestDefeat(&log, 1234, 2, q.what));
		}
		CHECK(defeats > 0);
		// Gone, dead and replaced villagers take their quests with them.
		memset(&log, 0, sizeof(log));
		for (int h = 0; h < 4; h++) OwQuestTake(&log, 0, 7, h, kNpcGuide, 1, 0);
		OwFolkGet(&folks, 7, 0);
		OwFolkGet(&folks, 7, 1)->died = 5;
		OwFolkGet(&folks, 7, 2)->gen = 1;
		OwQuestSweep(&log, &folks);
		CHECK(OwQuestFind(&log, 0, 7, 0) && !OwQuestFind(&log, 0, 7, 1) && !OwQuestFind(&log, 0, 7, 2) && OwQuestFind(&log, 0, 7, 3));
		static OwStory story;
		static OwInv bag;
		OwQuestEntry e = {.count = 3};
		story.keys[2] = 5, story.minis = kOwMiniBigBoo, story.rewards[2] = OwStoryReward(kOwHouse + 1);
		for (int i = 0; i < 12; i++) OwInvAdd(&bag, 23);
		CHECK(OwQuestHave(g, &story, &bag, &e, 2) == 3 && OwQuestHave((OwQuest){kQuestKeys, 0, 3}, &story, &bag, &e, 2) == 2);
		CHECK(OwQuestHave((OwQuest){kQuestHouse, 0, 2}, &story, &bag, &e, 2) == 2 && OwQuestHave((OwQuest){kQuestBring, 23, 10}, &story, &bag, &e, 2) == 12);
		OwFolk a = {.tier = {0, 3}};
		CHECK(OwTrust(1, NULL, 0, false) == 0 && OwTrust(0, NULL, 0, false) == 1 && OwTrust(1, &a, 0, true) == 1);
		CHECK(OwTrust(0, &a, 1, false) == 3 && OwTrust(1, &a, 1, true) == 3);
	}
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
