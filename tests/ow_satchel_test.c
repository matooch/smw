#include "test.h"
#include "ow_satchel.h"
#include "ow_clock.h"

static void CheckSatchels(void) {
  OwSatchels s = {0};
  OwInv v = {.item = {2, [8] = 3}, .count = {7, [8] = 99}, .helm = 80, .hitem = 2, .hcount = 3};
  CHECK(OwDeathLoss(&s, &v, 0, -20, 45, 0, 1, 119) == 11 && !s.used);
  CHECK(OwDeathLoss(&s, &v, 0, -20, 45, 1, 2, 119) == 29);
  CHECK(s.used == 1 && v.count[0] == 7 && !v.count[8] && !v.hcount);
  CHECK(OwDeathLoss(&s, &v, 0, -21, 45, 2, 5, 119) == 59);
  CHECK(s.used == 2 && !v.item[0] && v.helm == 80);
  OwInv other = {0};
  for (int i = 0; i < kOwSlots; i++)
    other.item[i] = 3, other.count[i] = 99;
  CHECK(!OwCollect(&s, &other, 1, -20, 45, 3));
  other.count[1] = 95;
  CHECK(OwCollect(&s, &other, 1, -20, 45, 4) == 4 && other.count[1] == 99);
  CHECK(s.used == 2 && s.bag[0].count[8] == 95);
  CHECK(OwCollect(&s, &v, 0, -20, 45, 99) == 98 && s.used == 1);
  CHECK(OwDrop(&s, &v, 0, 4, 5, 100, false) == 1 && v.count[0] == 94);
  CHECK(OwDrop(&s, &v, 0, 4, 5, 101, true) == 94 && !v.count[0]);
  CHECK(OwCollect(&s, &v, 1, 4, 5, 102) == 95 && v.count[0] == 95);
  s.difficulty = kDeathEasy;
  CHECK(OwDeathLoss(&s, &v, 0, 1, 2, 3, 7, 100) == 10 && v.count[0] == 95);
  s.difficulty = kDeathHard;
  CHECK(OwDeathLoss(&s, &v, 0, 1, 2, 3, 0, 100) == 25);
  for (int i = 0; i < kSatchelMax; i++)
    CHECK(OwDrop(&s, &v, 0, i, 5, 110 + i, false) == 1);
  CHECK(s.used == kSatchelMax && s.bag[0].death && s.bag[1].x == 1);
  OwExpire(&s, kOwDayFrames + 141);
  CHECK(!s.used);
  v.count[0] = 1;
  CHECK(OwDrop(&s, &v, 0, 0, 0, UINT32_MAX, false) == 1 && s.bag[0].item[0] == 3);
  OwExpire(&s, kOwDayFrames - 2);
  CHECK(s.used == 1);
  OwExpire(&s, kOwDayFrames - 1);
  CHECK(!s.used);
}

TEST_MAIN(CheckSatchels())
