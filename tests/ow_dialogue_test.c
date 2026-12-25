#include "test.h"
#include "ow_dialogue.h"
#include "ow_items.h"
#include "ow_village.h"
#include <string.h>

static const char *Fill(int line) {
  static char out[96];
  OwTalkFill(out, sizeof(out), OwTalkText(line), &(OwTalkWords){"ABCDEFGHIJKL", "ABCDEFGHIJKL", "ABCDEFGHIJKL", "ABCDEFGHIJKL", 9500, "Haunted manor", "right", "near the top",
    line == kOwGiveLine ? "99 ABCDEFGHIJKL" : "ABCDEFGHIJKLMNOPQRSTUVWX"});  // The give line has no verb.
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
  OwTalkAdvance(&d.player[0], npc.role, 1);
  CHECK(!strcmp(OwTalkText(d.player[0].line), "Trade?"));
  OwTalkAdvance(&d.player[0], npc.role, 1);
  CHECK(d.player[0].line == kOwBuy && d.player[0].npc == 5 && d.player[1].line);
  OwTalkStart(&d, 0, -42, &npc, 21600, &mood);
  CHECK(d.player[0].line == kOwNightLine);
  OwTalkAdvance(&d.player[0], npc.role, 1);
  CHECK(!d.player[0].line);
  // A second page, then the shop.
  mood.level = kLevelBest, mood.page = kPageBest;
  OwTalkStart(&d, 0, -42, &npc, 0, &mood);
  OwTalkAdvance(&d.player[0], npc.role, 1);
  CHECK(d.player[0].line == kOwBestLine && !d.player[0].cursor);
  OwTalkAdvance(&d.player[0], npc.role, 1);
  CHECK(d.player[0].line == kOwTradeLine);
  static const int after[kNpcRoles] = {kOwTradeLine, kOwUpgradeLine, kOwFortLine, kOwLiveLine};
  for (int role = 0; role < kNpcRoles; role++) {
    OwTalk t = {5, kOwTraitLine, 0};
    OwTalkAdvance(&t, role, 1);
    CHECK(t.line == after[role]);
    t = (OwTalk){5, kOwTraitLine, 0};
    OwTalkAdvance(&t, role, 0);  // Every stronghold is done.
    CHECK(t.line == (role == kNpcGuide ? kOwGateLine : after[role]));
  }
  // Ticket 233: a quest page closes a stranger's talk, or goes on to the trade of one who is trusted.
  static const int quest[] = {kOwWishLine, kOwWishLine + 1, kOwProgressLine, kOwLaterLine, kOwBusyLine, kOwOpenLine, kOwMoreLine};
  for (int i = 0; i < (int)(sizeof(quest) / sizeof(*quest)); i++)
    for (int role = 0; role < kNpcRoles; role++) {
      OwTalk q = {5, (uint16_t)quest[i], 0};
      OwTalkAdvance(&q, role, 1);
      CHECK(!q.line);
      q = (OwTalk){5, (uint16_t)quest[i], 1};
      OwTalkAdvance(&q, role, 1);
      CHECK(q.line == after[role] && q.npc == 5);
    }
  OwTalk t = {5, kOwOutLine, 0};
  OwTalkAdvance(&t, kNpcTrader, 1);
  CHECK(t.line == kOwFineLine);
  for (int line = kOwThanksLine; line <= kOwKeepLine; line++) {  // A gift ends the talk.
    t = (OwTalk){5, line, 0};
    OwTalkAdvance(&t, kNpcTrader, 1);
    CHECK(!t.line);
  }
  // Two smiths with different first traits: nothing in common but the shop talk.
  npc.role = kNpcSmith, mood.page = 0;
  int heard[2][9];
  for (int s = 0; s < 2; s++) {
    OwDialogue e = {0};
    mood.who.trait[0] = s ? kTraitCheerful : kTraitGruff, mood.who.trait[1] = s ? kTraitBrave : kTraitCurious;
    for (int i = 0; i < 9; i++) OwTalkStart(&e, 0, 7, &npc, 0, &mood), heard[s][i] = e.player[0].line;
  }
  int same = 0, shop = 0, own = 0;
  for (int i = 0; i < 9; i++) {
    own += heard[1][i] == kOwTraitLine + 2 * kTraitCheerful + 1;
    if (heard[0][i] != heard[1][i]) continue;
    same++, shop += heard[0][i] < kOwNightLine || heard[0][i] == kOwLikesLine || heard[0][i] == kOwDislikesLine;
  }
  CHECK(same == shop && same <= 4 && own == 1);
  // Same-day awards, two players and two villagers, then a dawn and the exact expiry frame.
  OwStory story = {.last_key = 4, .key_clock = 11};
  OwFolk a = {0}, b = {0};
  CHECK(OwFolkFirst(&a, 0, kDidTalk, 9));
  CHECK(OwTalkNews(&a, 0, &story, 10) == 4 && !OwFolkFirst(&a, 0, kDidTalk, 10));
  CHECK(!OwTalkNews(&a, 0, &story, 11) && OwTalkNews(&a, 1, &story, 11) == 4);
  CHECK(OwTalkNews(&b, 0, &story, 11) == 4);
  story.last_key = 2, story.key_clock = 13;
  CHECK(OwTalkNews(&a, 0, &story, 12) == 2);
  CHECK(OwFolkFirst(&a, 0, kDidTalk, kOwDayFrames));
  CHECK(!OwTalkNews(&a, 0, &story, kOwDayFrames));
  CHECK(OwTalkNews(&a, 1, &story, 11 + 3 * kOwDayFrames) == 2);
  CHECK(!OwTalkNews(&b, 0, &story, 12 + 3 * kOwDayFrames));
  CHECK(!OwStoryNextFort(kOwAllKeys));
  for (int key = 1; key <= 7; key++) {
    CHECK(OwStoryNextFort(kOwAllKeys ^ OwStoryBit(key)) == key);
    t = (OwTalk){5, kOwTraitLine, 0};
    OwTalkAdvance(&t, kNpcGuide, key);
    CHECK(t.line == kOwFortLine && t.cursor == key);
    OwTalkAdvance(&t, kNpcGuide, 0);  // Another player won the key while this page was up.
    CHECK(t.line == kOwHintLine + key - 1);
    OwTalkAdvance(&t, kNpcGuide, 0);
    CHECK(!t.line);
    for (int trait = 0; trait < kTraits; trait++) {
      mood = (OwTalkMood){.who = {.trait = {trait, kTraitBrave}}, .news = key};
      OwTalkStart(&d, 0, -42, &npc, 0, &mood);
      CHECK(d.player[0].line == (key % 3 == 1 ? kOwKeyLine + 3 * trait + key / 3 : kOwCommonLine + key - 1));
      OwTalkAdvance(&d.player[0], npc.role, 0);
      CHECK(d.player[0].line == kOwUpgradeLine);
    }
  }
  for (int trait = 0; trait < kTraits; trait++) {
    mood = (OwTalkMood){.who = {.trait = {trait}}, .ending = true};
    OwTalkStart(&d, 0, -42, &npc, 0, &mood);
    CHECK(d.player[0].line == (trait == kTraitBrave ? kOwBraveEnd : trait == kTraitTimid ? kOwTimidEnd :
          trait == kTraitGreedy ? kOwGreedyEnd : trait == kTraitLazy ? kOwLazyEnd : kOwEndingLine));
  }
  for (int level = kLevelFriend; level <= kLevelBest; level++) {
    mood = (OwTalkMood){.level = level, .news = 2};
    OwTalkStart(&d, 0, -42, &npc, 0, &mood);
    OwTalkAdvance(&d.player[0], npc.role, 1);
    CHECK(d.player[0].line == (level == kLevelFriend ? kOwUpgradeLine : kOwGiftLine + level - kLevelFriend));  // No gift, no words about one.
    mood.page = kPageLost;
    OwTalkStart(&d, 0, -42, &npc, 0, &mood);
    OwTalkAdvance(&d.player[0], npc.role, 1);
    CHECK(d.player[0].line == kOwLostLine);
    OwTalkAdvance(&d.player[0], npc.role, 1);
    CHECK(d.player[0].line == kOwUpgradeLine);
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
