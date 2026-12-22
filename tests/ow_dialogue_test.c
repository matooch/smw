#include "test.h"
#include "ow_dialogue.h"
#include <string.h>

static void Run(void) {
  OwDialogue d = {0};
  OwNpc npc = {.id = 5, .role = kNpcTrader};
  OwTalkStart(&d, 0, -42, &npc, 0);
  OwTalkStart(&d, 1, -42, &npc, 21599);
  CHECK(d.player[0].line == 2 && d.player[1].line == 3);
  OwTalkAdvance(&d.player[0]);
  CHECK(!strcmp(OwTalkText(d.player[0].line), "Trade?"));
  OwTalkAdvance(&d.player[0]);
  CHECK(d.player[0].line == kOwBuy && d.player[0].npc == 5 && d.player[1].line == 3);
  OwTalkStart(&d, 0, 42, &npc, 0);
  CHECK(d.player[0].line == 2);
  OwTalkStart(&d, 0, -42, &npc, 21600);
  CHECK(d.player[0].line == kOwNightLine);
  OwTalkAdvance(&d.player[0]);
  CHECK(!d.player[0].line);
  for (int role = 1; role < kNpcRoles; role++) {
    npc.role = role;
    OwTalkStart(&d, 2, role, &npc, 0);
    CHECK(d.player[2].line == role * kOwGreetings + 2);
    OwTalkAdvance(&d.player[2]);
    if (role == kNpcSmith) {
      CHECK(!strcmp(OwTalkText(d.player[2].line), "Upgrade?"));
      OwTalkAdvance(&d.player[2]);
      CHECK(d.player[2].line == kOwUpgrade && d.player[2].npc == npc.id);
      continue;
    }
    if (role == kNpcInnkeeper) {
      CHECK(!strcmp(OwTalkText(d.player[2].line), "Live here?"));
      OwTalkAdvance(&d.player[2]);
    }
    CHECK(!d.player[2].line);
  }
  for (int i = 1; i <= kOwTradeLine; i++) {
    const char *s = OwTalkText(i);
    size_t n = strcspn(s, "\n");
    CHECK(n && n <= 28);
    if (s[n]) CHECK(strlen(s + n + 1) <= 28 && !strchr(s + n + 1, '\n'));
  }
}
TEST_MAIN(Run())
