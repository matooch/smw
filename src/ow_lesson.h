#ifndef OW_LESSON_H
#define OW_LESSON_H

// Ticket 268: what a player who is new to a world is led through. One byte a player: the step, and whether the guide has
// spoken about it. Zero: nothing to learn, as in every older world. Pure; tests/ow_lesson_test.c.
#include "ow_inv.h"
#include <stdbool.h>

enum { kLessonNone, kLessonTalk, kLessonDig, kLessonBench, kLessonPlace, kLessonFurnace, kLessonOre, kLessonSword, kLessonTorch,
       kLessonSleep, kLessonFort, kLessons, kLessonStep = 15, kLessonTold = 16 };

typedef struct OwLessonFacts {
  bool bench, furnace;  // A player's own stands near.
  bool morning;         // It is day, and not the first one.
  bool found;           // The first stronghold.
} OwLessonFacts;

uint8_t OwLessonNext(uint8_t lesson, const OwInv *v, OwLessonFacts f);  // At most one step further. Talking is the guide's own to count.
const char *OwLessonGoal(uint8_t lesson);  // NULL when there is none.

#endif
