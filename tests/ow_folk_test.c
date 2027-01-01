#include "test.h"
#include "ow_dialogue.h"
#include "ow_trade.h"
#include "ow_village.h"
#include <string.h>

enum { kDay = kOwDayFrames, kSeed = 1234 };
static OwFolks f;

static void Personas(void) {
  int first[kTraits] = {0}, guards = 0, villages = 0, skills = 0;
  for (int left = -300000; left < 300000; left += 600) {
    int seen = 0, fighters = 0;
    for (int home = 0; home < 5; home++) {
      OwPersona p = OwPersonaOf(kSeed, left, home, 5, 0), again = OwPersonaOf(kSeed, left, home, 5, 0);
      CHECK(!memcmp(&p, &again, sizeof(p)));
      CHECK(p.trait[0] < kTraits && p.trait[1] < kTraits && p.trait[0] != p.trait[1]);
      CHECK(p.trait[0] >= kTraitPaired || p.trait[1] != (p.trait[0] ^ 1));
      CHECK(p.likes != p.dislikes && OwPrice(p.likes, false, 0) > 1 && OwPrice(p.dislikes, false, 0) > 1);
      CHECK(p.skill >= 1 && p.skill <= 5 && p.place >= -80 && p.place <= 80);
      if (p.fights) CHECK(!OwHasTrait(&p, kTraitTimid) && p.skill >= 3);
      if (OwHasTrait(&p, kTraitTimid)) CHECK(p.skill == 1);
      seen |= 1 << p.trait[0], first[p.trait[0]]++, fighters += p.fights, skills |= 1 << p.skill;
      // Whoever moves in next is somebody else.
      OwPersona next = OwPersonaOf(kSeed, left, home, 5, 1);
      CHECK(memcmp(&p, &next, sizeof(p)));
    }
    CHECK(__builtin_popcount(seen) >= 4);  // A mix. A guard who would have been timid is brave instead.
    guards += fighters > 0, villages++;
  }
  CHECK(guards == villages && skills == 62);
  for (int t = 0; t < kTraits; t++) CHECK(first[t] > villages / 4);
}

static void Levels(void) {
  static const int at[kLevels] = {0, 20, 45, 70, 90}, price[kLevels] = {600, 570, 540, 510, 510};
  for (int l = 0; l < kLevels; l++) {
    CHECK(OwLevelOf(at[l]) == l && (!l || OwLevelOf(at[l] - 1) == l - 1));
    CHECK(OwPrice(51, false, OwLevelDiscount(l)) == price[l]);  // The gold pick.
    CHECK(OwPrice(51, true, OwLevelDiscount(l)) == 300);
    for (int item = 1; item < 70; item++)  // Never cheaper than what they pay for it.
      CHECK(!OwPrice(item, false, 0) || OwPrice(item, false, OwLevelDiscount(l)) > OwPrice(item, true, 0));
  }
  memset(&f, 0, sizeof(f));
  OwFolk *a = OwFolkGet(&f, 100, 1);
  CHECK(OwFolkFirst(a, 0, kDidTalk, 50) && !OwFolkFirst(a, 0, kDidTalk, kDay - 1));
  CHECK(OwFolkFirst(a, 1, kDidTalk, 60) && OwFolkFirst(a, 0, kDidGift, 60) && OwFolkFirst(a, 0, kDidTalk, kDay));
  OwFolkWarm(a, 0, 44);
  CHECK(a->emote == kEmoteHeart && OwFolkPoints(&f, 100, 1, 0) == 44 && !OwFolkPoints(&f, 100, 1, 1) && !OwFolkPoints(&f, 100, 2, 0));
  OwFolkWarm(a, 0, 100);
  CHECK(a->points[0] == 100);
  OwFolkWarm(a, 0, -200);
  CHECK(a->points[0] == 0);
  a->grudge = 1;
  OwFolkWarm(a, 0, 100);
  CHECK(OwLevelOf(a->points[0]) < kLevelFriend);
}

static void Full(void) {
  memset(&f, 0, sizeof(f));
  for (int i = 0; i < kFolkMax; i++) {
    OwFolk *a = OwFolkGet(&f, i, 0);
    CHECK(a);
    a->points[2] = 5 + i % 90, a->day = 3;
  }
  f.rec[7].points[2] = 1, f.rec[7].died = 9;   // The least known is dead,
  f.rec[8].points[2] = 1, f.rec[8].gen = 1;    // someone died in this house,
  f.rec[9].points[2] = 1, f.rec[9].grudge = 1; // and this one lost a friend.
  f.rec[90].day = 2;  // Five points, like record 0, but met longer ago.
  CHECK(OwFolkGet(&f, 5000, 2) == &f.rec[90] && f.rec[90].left == 5000 && f.rec[90].home == 2);
  CHECK(!OwFolkFind(&f, 90, 0) && OwFolkFind(&f, 7, 0) && OwFolkFind(&f, 8, 0) && OwFolkFind(&f, 9, 0));
  for (int i = 0; i < kFolkMax; i++) f.rec[i].died = 1;
  CHECK(!OwFolkGet(&f, 6000, 0));  // Only deaths are left: a new villager stays a stranger, and can't be hurt.
  OwPersona p = OwPersonaOf(kSeed, 6000, 0, 3, 0);
  CHECK(OwFolkWound(NULL, &p, 99, 10) == kWoundNone);
  // Standings: the oldest at peace goes first.
  f.villages = 0;
  for (int i = 0; i < kStandingMax; i++) {
    OwBlame(&f, kSeed, i, 0, 1, 1, 0, i != 3, 1000 + i);
    CHECK(OwHostile(&f, 0, i) == (i != 3));
  }
  OwBlame(&f, kSeed, 900, 0, 1, 1, 0, true, 5000);
  CHECK(f.villages == kStandingMax && !OwStandingFind(&f, 3) && OwHostile(&f, 0, 0) && OwHostile(&f, 0, 900));
  OwBlame(&f, kSeed, 901, 0, 1, 1, 0, true, 5000);
  CHECK(f.villages == kStandingMax && !OwStandingFind(&f, 0) && OwHostile(&f, 0, 1) && OwHostile(&f, 0, 901));
}

static void Hostile(void) {
  memset(&f, 0, sizeof(f));
  CHECK(!OwBlame(&f, kSeed, 100, 1, 4, 15, 2, false, 1000));
  CHECK(OwWarned(&f, 2, 100, 1000) && !OwHostile(&f, 2, 100));
  CHECK(!OwBlame(&f, kSeed, 100, 2, 4, 15, 2, false, 1059));  // The same bomb or swing.
  CHECK(!OwWarned(&f, 2, 100, 1000 + kDay));
  CHECK(!OwBlame(&f, kSeed, 100, 1, 4, 15, 2, false, 1000 + kDay));  // A day later: only a warning again.
  CHECK(OwBlame(&f, kSeed, 100, 1, 4, 15, 2, false, 1100 + kDay));
  CHECK(OwHostile(&f, 2, 100) && !OwHostile(&f, 1, 100) && !OwHostile(&f, 2, 700));
  CHECK(OwFine(&f, 2, 100, 0) == 100 && OwFine(&f, 2, 100, 7) == 380 && !OwFine(&f, 1, 100, 0));
  OwMakePeace(&f, 2, 100, 2 * kDay);
  CHECK(!OwHostile(&f, 2, 100) && !OwWarned(&f, 2, 100, 2 * kDay));
  // A death turns them at once and costs five times as much. Friends of the dead stay cold.
  int friend = 0;
  for (int i = 0; i < 4; i++) {
    OwFolkWarm(OwFolkGet(&f, 100, i), 2, 80);
    int g = OwFolkFriend(kSeed, 100, i, 4);
    CHECK(g >= 0 && g < 4 && g != i);
  }
  int dead = OwFolkFriend(kSeed, 100, friend, 4);
  CHECK(OwBlame(&f, kSeed, 100, dead, 4, 15, 2, true, 3 * kDay) && OwFine(&f, 2, 100, 0) == 500);
  CHECK(OwFolkPoints(&f, 100, friend, 2) == 44 && OwFolkFind(&f, 100, friend)->grudge == 4);
  for (int i = 0; i < 40; i++) OwBlame(&f, kSeed, 100, dead, 4, 0, 2, true, 3 * kDay);
  CHECK(OwFine(&f, 2, 100, 7) == 25 * 380);  // The most a fine can be.
  CHECK(OwFolkFriend(kSeed, 100, 0, 1) == -1);
}

static const OwTowns none;

static void Death(void) {
  memset(&f, 0, sizeof(f));
  OwVillage v = OwVillageAt(kSeed, OwNearestVillageStart(kSeed, 0));
  int x0 = v.left - 100, y0 = v.floor - 16;
  OwTown t, before;
  uint32_t clock = 5 * kDay - 100;
  OwNpcStep(&before, &f, &none, kSeed, x0, y0, 0, clock, NULL, NULL);
  OwPersona p = OwPersonaOf(kSeed, v.left, 1, before.count, 0);
  OwFolk *a = OwFolkGet(&f, v.left, 1);
  OwFolkWarm(a, 0, 60);
  int hits = 0;
  while (OwFolkWound(a, &p, 3, clock) != kWoundDied) {
    CHECK(OwFolkWound(a, &p, 3, clock) == kWoundNone);  // Safe for a moment.
    CHECK(OwFolkHp(a, &p, clock) == OwFolkMaxHp(&p) - 3 * ++hits);
    clock += kFolkSafe;
  }
  CHECK(hits == (OwFolkMaxHp(&p) - 1) / 3);
  uint32_t died = clock;
  for (int day = 0; day < 5; day++) {  // The house stands empty for five days, whether or not anyone looks.
    OwNpcStep(&t, &f, &none, kSeed, x0, y0, 0, (died / kDay + day) * kDay + (day ? 0 : died % kDay), NULL, NULL);
    CHECK(t.actors[1].state == kNpcGone && t.actors[1].graves == 1 && t.actors[1].who == before.actors[1].who);
    CHECK(!OwTownFind(&t, before.actors[1].id) && OwTownFind(&t, before.actors[0].id));
  }
  OwNpcStep(&t, &f, &none, kSeed, x0, y0, 0, (died / kDay + 5) * kDay, NULL, NULL);
  const OwNpc *n = &t.actors[1];
  CHECK(n->state != kNpcGone && n->graves == 1 && n->id != before.actors[1].id && n->role == before.actors[1].role && n->hp == n->hp_max);
  CHECK(!OwFolkPoints(&f, v.left, 1, 0) && OwFolkFind(&f, v.left, 1)->gen == 1);
  for (int i = 0; i < t.count; i++)
    if (i != 1) CHECK(t.actors[i].id == before.actors[i].id);
}

static void Moves(void) {
  OwPersona brave = {.trait = {kTraitBrave, kTraitCurious}, .skill = 3, .fights = 1}, timid = {.trait = {kTraitTimid, kTraitCurious}, .skill = 1},
            plain = {.trait = {kTraitGruff, kTraitCurious}, .skill = 2};
  const OwPersona *who[] = {&brave, &timid, &plain};
  static const int mode[] = {kFolkFight, kFolkFlee, kFolkDodge};
  for (int i = 0; i < 3; i++) {
    memset(&f, 0, sizeof(f));
    OwFolk *a = OwFolkGet(&f, 100, 0);
    a->points[0] = 1;
    uint32_t c = 1000;
    OwFolkMove(a, who[i], 200, false, 0, 0, 640, c);
    OwFolkAlarm(a, kFoeEnemy, 260, 60);
    OwFolkAlarm(a, kFoeEnemy, 100, 100);  // The nearest counts.
    OwFolkMove(a, who[i], 200, false, 0, 0, 640, ++c);
    OwFolk once = *a;
    OwFolkMove(a, who[i], 200, false, 0, 0, 640, c);  // A second zone in the same frame changes nothing.
    CHECK(!memcmp(&once, a, sizeof(once)));
    CHECK(a->mode == mode[i] && a->emote == (i ? kEmoteFear : kEmoteAnger));
    int struck = 0, home = 0;
    for (int n = 0; n < 200; n++) {
      int near = a->x > 260 ? a->x - 260 : 260 - a->x;
      if (near <= 72) OwFolkAlarm(a, kFoeEnemy, 260, near);
      OwFolkMove(a, who[i], 200, false, 0, 0, 640, ++c);
      CHECK(a->x >= 0 && a->x <= 640);
      struck += a->swing == kFolkStrike, home |= a->x == 0;
    }
    CHECK(i ? !struck : struck == 2);
    CHECK(home == (i == 1));
    if (i == 2) CHECK(a->x < 200);
    // Hurt fighters run too.
    if (!i) {
      a->wound = 10, a->hurt = c - 20;
      OwFolkAlarm(a, kFoeEnemy, 260, 10);
      OwFolkMove(a, who[i], 200, false, 0, 0, 640, ++c);
      CHECK(a->mode == kFolkFlee);
    }
    for (int n = 0; n < 900; n++) OwFolkMove(a, who[i], 200, false, 0, 0, 640, ++c);
    CHECK(a->mode == kFolkCalm && a->x == 200);  // Back to their day.
  }
  // Seen again later: no alarm lasts while nobody is near. Someone without a story gives the record back.
  memset(&f, 0, sizeof(f));
  OwFolk *a = OwFolkGet(&f, 100, 0);
  OwFolkMove(a, &timid, 200, false, 0, 0, 640, 1000);
  a = OwFolkGet(&f, 100, 0);
  OwFolkAlarm(a, kFoeEnemy, 260, 60);
  OwFolkMove(a, &timid, 200, false, 0, 0, 640, 1001);
  CHECK(a->mode == kFolkFlee);
  OwFolkMove(a, &timid, 300, false, 0, 0, 640, 9000);
  CHECK(!OwFolkFind(&f, 100, 0));
}

static void RaidFriends(void) {
  OwPersona plain = {.trait = {kTraitGruff, kTraitCurious}, .skill = 2};
  OwPersona guard = plain, timid = plain;
  guard.fights = 1;
  timid.trait[1] = kTraitTimid;
  int hp = OwFolkMaxHp(&plain);
  CHECK(OwFolkJoins(&guard, kLevelStranger, hp, false));
  CHECK(!OwFolkJoins(&plain, OwLevelOf(69), hp, false));
  CHECK(OwFolkJoins(&plain, OwLevelOf(70), hp, false));
  CHECK(!OwFolkJoins(&timid, kLevelBest, hp, false));
  CHECK(!OwFolkJoins(&guard, kLevelBest, hp / 2, false));
  CHECK(!OwFolkJoins(&plain, kLevelClose, hp - 1, true));
  CHECK(OwFolkJoins(&plain, kLevelClose, hp, true));

  OwFolk a = {.used = 1};
  a.points[1] = 60;
  OwFolkThankDefender(&a, 1);
  CHECK(a.points[0] == 0 && a.points[1] == 70);
  OwFolk dead = {.died = 1};
  OwFolkThankDefender(&dead, 1);
  CHECK(dead.points[1] == 0);

  OwFolkAlarm(&a, kFoeFollow, 240, 60);
  OwFolkMove(&a, &plain, 200, true, 200, 0, 640, 1000);
  CHECK(a.mode == kFolkFight && a.x > 200 && !a.swing);
  OwFolkAlarm(&a, kFoeFollow, 206, 6);
  OwFolkMove(&a, &plain, 200, true, 200, 0, 640, 1001);
  CHECK(!a.swing);  // Reaching a player isn't an attack.
  OwFolkAlarm(&a, kFoeCover, 210, 7);
  OwFolkMove(&a, &plain, 200, true, 200, 0, 640, 1002);
  CHECK(a.swing == kFolkSwing);
  OwFolkAlarm(&a, kFoeShelter, 200, UINT16_MAX);
  OwFolkMove(&a, &plain, 200, true, 200, 0, 640, 1003);
  CHECK(a.mode == kFolkFlee && a.x < 203);
}

// Ticket 281: players 5-8 count as much as the first four.
static void LastPlayers(void) {
  static OwFolks f;
  OwPersona plain = {.trait = {kTraitCheerful, kTraitCurious}, .skill = 2};
  OwFolk *a = OwFolkGet(&f, 100, 0);
  OwFolkWarm(a, 7, 30);
  a->x = a->goal = 200, a->day = 1;
  for (uint32_t c = 3 * kOwDayFrames; c < 3u * kOwDayFrames + 1200; c++) OwFolkMove(a, &plain, 200, false, 0, 0, 640, c);
  CHECK(OwFolkPoints(&f, 100, 0, 7) == 30);  // Not forgotten when nothing happens.
  for (int i = 1; i < kFolkMax; i++) OwFolkWarm(OwFolkGet(&f, 1000 + i, 0), 0, 20);
  OwFolkGet(&f, 5000, 0);
  CHECK(OwFolkPoints(&f, 100, 0, 7) == 30);  // Nor the first to go from a full table.
  memset(&f, 0, sizeof(f));
  for (int i = 0; i < kStandingMax; i++) OwBlame(&f, 1, i, 0, 0, 0, i ? 0 : 7, i == 0, 1000);
  OwBlame(&f, 1, 900, 0, 0, 0, 0, true, 1000);
  CHECK(OwHostile(&f, 7, 0) && !OwStandingFind(&f, 1));
}

static void Run(void) {
  LastPlayers();
  RaidFriends();
  Personas();
  Levels();
  Full();
  Hostile();
  Death();
  Moves();
  printf("villagers %zu x %d, villages %zu x %d, table %zu bytes\n", sizeof(OwFolk), kFolkMax, sizeof(OwStanding), kStandingMax, sizeof(OwFolks));
}
static void Best(void) {  // Ticket 084i: who comes up to the roof.
  static OwFolks f;
  int level;
  CHECK(!OwFolkBest(&f, 15, &level) && level == kLevelStranger);
  OwFolkWarm(OwFolkGet(&f, 100, 0), 0, 44);
  CHECK(!OwFolkBest(&f, 15, &level));  // Not friends yet.
  OwFolkWarm(OwFolkGet(&f, 100, 1), 0, 50);
  OwFolkWarm(OwFolkGet(&f, 900, 2), 3, 95);
  CHECK(OwFolkBest(&f, 1, &level) == OwFolkFind(&f, 100, 1) && level == kLevelFriend);  // Player 4 isn't in the fight.
  CHECK(OwFolkBest(&f, 9, &level) == OwFolkFind(&f, 900, 2) && level == kLevelBest);
  OwFolkFind(&f, 900, 2)->died = 1;
  CHECK(OwFolkBest(&f, 9, &level) == OwFolkFind(&f, 100, 1));
}

TEST_MAIN(Run(); Best())
