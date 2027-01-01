#include "test.h"
#include "ow_dialogue.h"
#include "ow_items.h"
#include "ow_lesson.h"
#include "ow_npc.h"
#include "ow_world.h"
#include <string.h>

static void Give(OwInv *v, int item, int n) { while (n--) OwInvAdd(v, item); }

static void Run(void) {
  OwInv v = {0};
  OwLessonFacts none = {0};
  uint8_t s = kLessonTalk;
  CHECK(OwLessonNext(0, &v, (OwLessonFacts){true, true, true, true}) == 0);  // An older world stays quiet.
  CHECK(OwLessonNext(s, &v, none) == s && OwLessonNext(s | kLessonTold, &v, none) == (s | kLessonTold));
  s = kLessonDig;
  Give(&v, kOwStone, 8);
  CHECK(OwLessonNext(s, &v, none) == s);
  Give(&v, kOwDirt, 4);
  CHECK((s = OwLessonNext(s | kLessonTold, &v, none)) == kLessonBench);  // A new step: the guide has something to say again.
  Give(&v, kMatBench, 1);
  CHECK((s = OwLessonNext(s, &v, none)) == kLessonPlace && OwLessonNext(s, &v, none) == s);
  CHECK((s = OwLessonNext(s, &v, (OwLessonFacts){.bench = true})) == kLessonFurnace);
  CHECK((s = OwLessonNext(s, &v, (OwLessonFacts){.furnace = true})) == kLessonOre);
  Give(&v, kMatCopper, 6);
  CHECK((s = OwLessonNext(s, &v, none)) == kLessonSword && OwLessonNext(s, &v, none) == s);
  Give(&v, kOwItemCopperSword, 1);
  CHECK(OwLessonNext(kLessonTalk, &v, none) == kLessonTorch);
  CHECK((s = OwLessonNext(s, &v, none)) == kLessonTorch && OwLessonNext(s, &v, none) == s);
  Give(&v, kOwItemTorch, 4);
  CHECK((s = OwLessonNext(s, &v, none)) == kLessonSleep);
  CHECK((s = OwLessonNext(s, &v, (OwLessonFacts){.morning = true})) == kLessonFort);
  CHECK(OwLessonNext(s, &v, (OwLessonFacts){.found = true}) == kLessonNone);
  for (int i = 1; i < kLessons; i++) CHECK(OwLessonGoal(i) && strlen(OwLessonGoal(i)) <= 22);
  // What the guide says for each step ends by itself; the last one goes on to where the stronghold is.
  for (int step = 1; step < kLessons; step++) {
    OwTalk t = {5, OwLessonLine(step), 0};
    int pages = 0;
    for (; t.line && t.line != kOwFortLine && pages < 20; pages++) {
      CHECK(t.line >= kOwLessonLine && t.line < kOwLessonEnd && *OwTalkText(t.line));
      OwTalkAdvance(&t, kNpcGuide, 1);
    }
    CHECK(pages == (step == 1 ? 7 : step == kLessonFurnace || step == kLessonTorch ? 2 : 1) && !!t.line == (step == kLessonFort));
  }
}

TEST_MAIN(Run())
