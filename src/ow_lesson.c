#include "ow_lesson.h"
#include "ow_craft.h"
#include "ow_items.h"
#include "ow_world.h"
#include <stddef.h>

static bool HasSword(const OwInv *v) {
  for (int i = 0; i < kOwSlots; i++)
    if (v->item[i] >= kOwItemCopperSword && v->item[i] < kOwItemCopperSword + 4) return true;
  return false;
}

static bool Done(int step, const OwInv *v, OwLessonFacts f) {
  switch (step) {
    case kLessonDig: return (OwInvCount(v, kOwStone) >= 8 && OwInvCount(v, kOwDirt) >= 4) || OwInvCount(v, kMatBench) || f.bench;
    case kLessonBench: return OwInvCount(v, kMatBench) || f.bench;
    case kLessonPlace: return f.bench;
    case kLessonFurnace: return f.furnace;
    case kLessonOre: return OwInvCount(v, kMatCopper) >= 6 || OwInvCount(v, 32) >= 2;
    case kLessonTorch: return OwInvCount(v, kOwItemTorch) >= 4;
    case kLessonSleep: return f.morning;
    case kLessonFort: return f.found;
  }
  return false;
}

uint8_t OwLessonNext(uint8_t lesson, const OwInv *v, OwLessonFacts f) {
  int step = lesson & kLessonStep;
  if (!step) return 0;
  if (f.found) return kLessonNone;
  if (step <= kLessonSword && HasSword(v)) return kLessonTorch;  // Whoever makes one first knows the rest.
  if (!Done(step, v, f)) return lesson;
  return step + 1 < kLessons ? step + 1 : kLessonNone;
}

const char *OwLessonGoal(uint8_t lesson) {
  static const char *const goals[kLessons] = {NULL, "TALK TO THE GUIDE", "DIG 8 STONE, 4 DIRT", "MAKE A BENCH", "PLACE YOUR BENCH", "MAKE A FURNACE",
                                              "FIND 6 COPPER ORE", "MAKE A COPPER SWORD", "MAKE 4 TORCHES", "SLEEP UNTIL DAWN", "FIND ROOT FORT"};
  int step = lesson & kLessonStep;
  return step < kLessons ? goals[step] : NULL;
}
