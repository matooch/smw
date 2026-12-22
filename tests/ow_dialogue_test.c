#include "test.h"
#include "ow_dialogue.h"
#include "ow_items.h"
#include "ow_village.h"
#include <string.h>

static const char *Fill(int line) {
  static char out[96];
  OwTalkFill(out, sizeof(out), OwTalkText(line), &(OwTalkWords){"ABCDEFGHIJKL", "SPROUT", "ABCDEFGHIJKL", "ABCDEFGHIJKL", 9500, "Haunted manor", "right", "near the top"});
  return out;
}

static void Run(void) {
  OwDialogue d = {0};
  OwNpc npc = {.id = 5, .who = 5, .role = kNpcTrader};
  OwTalkMood mood = {.who = {.trait = {kTraitGruff, kTraitCurious}}};
  // A stranger's talks alternate between work and small talk; who they are sets where the cycle starts.
  OwTalkStart(&d, 0, -42, &npc, 0, &mood);
  OwTalkStart(&d, 1, -42, &npc, 21599, &mood);
  CHECK(d.player[0].line >= 1 && d.player[0].line <= kOwGreetings);
  CHECK(d.player[1].line == kOwTraitLine + 2 * kTraitGruff + 1);
  OwTalkAdvance(&d.player[0], npc.role, true);
  CHECK(!strcmp(OwTalkText(d.player[0].line), "Trade?"));
  OwTalkAdvance(&d.player[0], npc.role, true);
  CHECK(d.player[0].line == kOwBuy && d.player[0].npc == 5 && d.player[1].line);
  OwTalkStart(&d, 0, -42, &npc, 21600, &mood);
  CHECK(d.player[0].line == kOwNightLine);
  OwTalkAdvance(&d.player[0], npc.role, true);
  CHECK(!d.player[0].line);
  // A second page, then the shop.
  mood.level = kLevelBest, mood.page = kPageBest;
  OwTalkStart(&d, 0, -42, &npc, 0, &mood);
  OwTalkAdvance(&d.player[0], npc.role, true);
  CHECK(d.player[0].line == kOwBestLine && !d.player[0].cursor);
  OwTalkAdvance(&d.player[0], npc.role, true);
  CHECK(d.player[0].line == kOwTradeLine);
  static const int after[kNpcRoles] = {kOwTradeLine, kOwUpgradeLine, kOwFortLine, kOwLiveLine};
  for (int role = 0; role < kNpcRoles; role++) {
    OwTalk t = {5, kOwTraitLine, 0};
    OwTalkAdvance(&t, role, true);
    CHECK(t.line == after[role]);
    t = (OwTalk){5, kOwTraitLine, 0};
    OwTalkAdvance(&t, role, false);  // Every stronghold is done: the guide has no more to say.
    CHECK(t.line == (role == kNpcGuide ? 0 : after[role]));
  }
  OwTalk t = {5, kOwOutLine, 0};
  OwTalkAdvance(&t, kNpcTrader, true);
  CHECK(t.line == kOwFineLine);
  for (int line = kOwThanksLine; line <= kOwKeepLine; line++) {  // A gift ends the talk.
    t = (OwTalk){5, line, 0};
    OwTalkAdvance(&t, kNpcTrader, true);
    CHECK(!t.line);
  }
  // Two smiths with different first traits: nothing in common but the shop talk.
  npc.role = kNpcSmith, mood.page = 0, mood.keys = 4;
  int heard[2][9];
  for (int s = 0; s < 2; s++) {
    OwDialogue e = {0};
    mood.who.trait[0] = s ? kTraitCheerful : kTraitGruff, mood.who.trait[1] = s ? kTraitBrave : kTraitCurious;
    for (int i = 0; i < 9; i++) OwTalkStart(&e, 0, 7, &npc, 0, &mood), heard[s][i] = e.player[0].line;
  }
  int same = 0, shop = 0, own = 0;
  for (int i = 0; i < 9; i++) {
    own += heard[1][i] == kOwKeyLine + 3 * kTraitCheerful + 1;  // Four keys: the middle line.
    if (heard[0][i] != heard[1][i]) continue;
    same++, shop += heard[0][i] < kOwNightLine || heard[0][i] == kOwLikesLine || heard[0][i] == kOwDislikesLine;
  }
  CHECK(same == shop && same <= 4 && own == 1);
  // News of a key comes first, while there is a line for that number of keys.
  for (int keys = 1; keys <= 7; keys++) {
    mood = (OwTalkMood){.who = {.trait = {kTraitTimid, kTraitBrave}}, .keys = keys, .news = true};
    OwTalkStart(&d, 0, -42, &npc, 0, &mood);
    int line = d.player[0].line, about = line >= kOwKeyLine && line < kOwLovedLine;
    CHECK(about == (keys % 3 == 1) && (!about || line == kOwKeyLine + 3 * kTraitTimid + keys / 3));
  }
  // Every line fits the box with the longest words in it, and has only glyphs of the font.
  size_t longest = 0;
  for (int i = 0; i < 1000; i++) {
    char name[kOwVillageNameSize];
    OwVillageName(1234, i * 600, name);
    CHECK(strlen(name) <= 12);
  }
  for (int i = 0; i <= kOwItemIdMax; i++) CHECK(!OwItem(i)->name || strlen(OwItem(i)->name) <= 12);
  for (int i = 1; i < kOwLineEnd; i++) {
    if (OwShopOpen(i)) continue;
    const char *s = Fill(i);
    size_t n = strcspn(s, "\n");
    CHECK(n && n <= 28);
    if (s[n]) CHECK(strlen(s + n + 1) <= 28 && !strchr(s + n + 1, '\n'));
    if (strlen(s) > longest) longest = strlen(s);
    if (n > 28 || (s[n] && strlen(s + n + 1) > 28)) printf("too long: %s\n", s);
    for (const char *p = s; *p; p++)
      CHECK(*p == '\n' || (*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || strchr(" .:-/\\_?%<>!,'", *p));
    for (int j = 1; j < i; j++) CHECK(strcmp(OwTalkText(i), OwTalkText(j)));
  }
  printf("longest line %zu\n", longest);
}
TEST_MAIN(Run())
