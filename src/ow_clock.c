// Day/night clock (ticket 049). See ow_clock.h. Integer math only (WORKFLOW rule 7).
#include "ow_clock.h"

int OwDayPhase(uint32_t clock) {
  // clock % kOwDayFrames is 0..35999, so *100 fits in uint32_t; no floats, no overflow.
  return (int)(((clock % kOwDayFrames) * 100u) / kOwDayFrames);
}

bool OwIsNight(uint32_t clock) {
  // floor(phase) >= 60 is exact: the phase reaches 60 exactly at frame 0.6*kOwDayFrames,
  // which is an integer (21600 of 36000).
  return OwDayPhase(clock) >= 60;
}

int OwStarlight(uint32_t clock) {
  enum { kTenth = kOwDayFrames / 10, kFade = kTenth * 9 / 10 };
  int t = clock % kOwDayFrames;
  int in = t - 5 * kTenth, out = 9 * kTenth + kFade - t;  // Dusk and dawn as in ow_tint.c.
  int n = in < out ? in : out;
  return n <= 0 ? 0 : n >= kFade ? 255 : n * 255 / kFade;
}
