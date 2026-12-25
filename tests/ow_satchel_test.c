#include "test.h"
#include "ow_satchel.h"
#include "ow_clock.h"
#include "ow_items.h"

static void CheckSatchels(void) {
  OwSatchels s = {.difficulty = kDeathEasy};
  OwInv v = {.item = {2, [8] = 3}, .count = {7, [8] = 99}, .helm = 80, .hitem = 2, .hcount = 3};
  // Ticket 220. Easy: a tenth of the coins, nothing left behind.
  CHECK(OwDeathLoss(&s, &v, 0, -20, 45, 0, 119) == 11 && !s.used && v.count[0] == 7);
  // Normal: pack, belt and cursor, a quarter of the coins; what is worn stays.
  s.difficulty = kDeathNormal;
  CHECK(OwDeathLoss(&s, &v, 0, -20, 45, 1, 119) == 29);
  CHECK(s.used == 1 && !v.item[0] && !v.count[8] && !v.hcount && v.helm == 80);
  v = (OwInv){.item = {2}, .count = {7}, .equip = 17, .helm = 80, .vest = 81, .acc = {127, 128}};
  // Hard: everything, half the coins.
  s.difficulty = kDeathHard;
  CHECK(OwDeathLoss(&s, &v, 1, -21, 45, 2, 119) == 59);
  CHECK(s.used == 2 && !v.item[0] && !v.equip && !v.helm && !v.vest && !v.acc[0] && !v.acc[1]);
  CHECK(s.bag[1].item[kOwSlots + 1] == 17 && s.bag[1].item[kOwSlots + 5] == 128);
  OwInv back = {0};
  CHECK(OwCollect(&s, &back, 0, -21, 45, 50) == 12 && s.used == 1);
  // Keys stay.
  v = (OwInv){.item = {kOwItemKey1}, .count = {1}};
  CHECK(!OwDeathLoss(&s, &v, 0, 0, 0, 3, 0) && s.used == 1 && v.count[0] == 1);
  // A death bag lies two days, one on Hard; a thrown one a day.
  OwSatchels t = {.used = 2, .bag = {{.death = 1}, {.death = 0}}};
  OwExpire(&t, kOwDayFrames, 2);
  CHECK(t.used == 1 && t.bag[0].death);
  OwExpire(&t, 2 * kOwDayFrames - 1, 2);
  CHECK(t.used == 1);
  OwExpire(&t, kOwDayFrames, 1);
  CHECK(!t.used);
  // A full table: the newest bag of a player is never given up.
  t = (OwSatchels){0};
  v = (OwInv){.item = {2}, .count = {99}};
  CHECK(OwDrop(&t, &v, 1, 500, 5, 1, false) == 1);
  for (int i = 1; i < kSatchelMax; i++) CHECK(OwDrop(&t, &v, 0, i, 5, 1 + i, false) == 1);
  CHECK(OwDrop(&t, &v, 0, 600, 5, 99, false) == 1 && t.bag[0].x == 500 && t.bag[1].x == 2);
  s = (OwSatchels){0};
  v = (OwInv){.item = {2, [8] = 3}, .count = {7, [8] = 99}, .hitem = 2, .hcount = 3};
  CHECK(OwDeathLoss(&s, &v, 0, -20, 45, 1, 0) == 0 && s.used == 1);
  v = (OwInv){.item = {2}, .count = {7}};
  OwDeathLoss(&s, &v, 0, -20, 45, 2, 0);
  OwInv other = {0};
  for (int i = 0; i < kOwSlots; i++)
    other.item[i] = 3, other.count[i] = 99;
  CHECK(!OwCollect(&s, &other, 1, -20, 45, 3));
  other.count[1] = 95;
  CHECK(OwCollect(&s, &other, 1, -20, 45, 4) == 4 && other.count[1] == 99);
  CHECK(s.used == 2 && s.bag[0].count[8] == 95);
  v = (OwInv){0};
  CHECK(OwCollect(&s, &v, 0, -20, 45, 99) == 112 && !s.used);
  v = (OwInv){.item = {3}, .count = {95}};
  CHECK(OwDrop(&s, &v, 0, 4, 5, 100, false) == 1 && v.count[0] == 94);
  CHECK(OwDrop(&s, &v, 0, 4, 5, 101, true) == 94 && !v.count[0]);
  CHECK(OwCollect(&s, &v, 1, 4, 5, 102) == 95 && v.count[0] == 95);
  v.count[0] = 1;
  s = (OwSatchels){0};
  CHECK(OwDrop(&s, &v, 0, 0, 0, UINT32_MAX, false) == 1 && s.bag[0].item[0] == 3);
  OwExpire(&s, kOwDayFrames - 2, 2);
  CHECK(s.used == 1);
  OwExpire(&s, kOwDayFrames - 1, 2);
  CHECK(!s.used);
}

TEST_MAIN(CheckSatchels())
