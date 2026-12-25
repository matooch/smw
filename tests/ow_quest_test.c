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
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
