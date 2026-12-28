#include "test.h"
#include <string.h>
#include "ow_yoshi.h"

static OwYoshis t;
enum { kDay = kOwDayFrames };

static void Raise(void) {
  uint32_t c = 5 * kDay + 100;
  OwYoshi *a = OwYoshiLay(&t, 1234, 2, -40, 100, c);
  CHECK(a && a->id == 1 && a->stage == kYoshiEgg && a->owner == 2 && OwYoshiEggAt(&t, -40, 100) == a && !OwYoshiEggAt(&t, -39, 100));
  CHECK(a->x == -40 * 16 + 8 && a->y == 101 * 16);
  CHECK(OwYoshiFeed(a, 110, c) == kFeedNo);
  CHECK(!OwYoshiHatch(a, 7 * kDay - 1) && OwYoshiHatch(a, 7 * kDay) && !OwYoshiHatch(a, 7 * kDay) && a->stage == kYoshiBaby);
  // Three meals, one a day. Stones are not food.
  c = 7 * kDay;
  CHECK(OwYoshiFeed(a, 3, c) == kFeedNo && OwYoshiFeed(a, 110, c) == kFeedYes && OwYoshiFeed(a, 110, c + kDay - 1) == kFeedFull);
  CHECK(OwYoshiFeed(a, 114, c + kDay) == kFeedYes && a->stage == kYoshiBaby);
  c += 4 * kDay;  // It waits for the third.
  CHECK(OwYoshiFeed(a, kYoshiHatchFeed, c) == kFeedGrown && a->stage == kYoshiGrown);
  CHECK(OwYoshiFood(a, c) == 1 && !OwYoshiFood(a, c + kDay));
  // Food lasts, but never more than three days, and hunger never kills.
  c += 50 * kDay;
  CHECK(!OwYoshiFood(a, c) && OwYoshiHealth(a, c) == kYoshiHp);
  for (int i = 0; i < 3; i++) CHECK(OwYoshiFeed(a, 110, c) == kFeedYes);
  CHECK(OwYoshiFood(a, c) == 3 && OwYoshiFeed(a, 110, c) == kFeedFull);
  // Wounds heal with time or food; death is final.
  CHECK(!OwYoshiWound(a, 5, c) && OwYoshiHealth(a, c) == 7 && OwYoshiHealth(a, c + 2 * kYoshiHealFrames) == 9 && OwYoshiHealth(a, c + kDay) == kYoshiHp);
  CHECK(OwYoshiFeed(a, 111, c) == kFeedYes && OwYoshiHealth(a, c) == 11);
  a->place = kYoshiRidden;
  CHECK(OwYoshiAway(&t, 2) == a && !OwYoshiAway(&t, 1) && !OwYoshiCheck(&t));
  CHECK(!OwYoshiWound(a, 10, c) && OwYoshiWound(a, 1, c) && a->stage == kYoshiDead && !OwYoshiAlive(a) && !OwYoshiAway(&t, 2));
  CHECK(OwYoshiFeed(a, 110, c) == kFeedNo && !OwYoshiHatch(a, c + kDay) && !OwYoshiHealth(a, c + kDay) && !OwYoshiWound(a, 1, c));
  CHECK(!OwYoshiCheck(&t) && OwYoshiFind(&t, 1) == a);
}

static void Full(void) {
  memset(&t, 0, sizeof(t));
  unsigned names = 0, colors = 0;
  for (int i = 0; i < kYoshiMax; i++) {
    OwYoshi *a = OwYoshiLay(&t, 77, 0, i * 40, 100, 0);
    CHECK(a && a->id == (uint32_t)i + 1);
    names |= 1u << a->name;
    if (i < 4) colors |= 1u << a->color;
  }
  CHECK(names == 0xffffffffu && colors == 15 && !OwYoshiLay(&t, 77, 0, 0, 0, 0));
  CHECK(OwYoshiHousehold(&t, 14, 106) == 1 && OwYoshiHousehold(&t, 20, 100) == 0 && !OwYoshiHousehold(&t, 0, 107));
  OwYoshiWound(&t.rec[9], 99, 50);
  OwYoshiWound(&t.rec[5], 99, 60);
  CHECK(OwYoshiLay(&t, 77, 0, 0, 0, 100) == &t.rec[9] && t.rec[9].id == 33 && !OwYoshiFind(&t, 10) && !OwYoshiCheck(&t));
  CHECK(OwYoshiRoom(0) == 2 && OwYoshiRoom(1) == 4 && OwYoshiRoom(2) == 6 && OwYoshiRoom(9) == 6);
  // What a table may not hold.
  t.rec[1].id = 1;
  CHECK(OwYoshiCheck(&t));
  t.rec[1].id = 2;
  for (int i = 0; i < 2; i++) t.rec[i].stage = kYoshiGrown, t.rec[i].meals = 3, t.rec[i].place = kYoshiOut + i;
  CHECK(OwYoshiCheck(&t));
  t.rec[1].owner = 3;
  CHECK(!OwYoshiCheck(&t));
}

TEST_MAIN(Raise(); Full(); printf("Yoshis %zu x %d\n", sizeof(OwYoshi), kYoshiMax))
