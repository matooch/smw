#ifndef OW_CLOCK_H
#define OW_CLOCK_H

// Day/night clock (ticket 049). Pure: integer math only, no game headers, no state of its
// own; unit-tested in tests/ow_clock_test.c. The clock value lives in g_ow.clock
// (src/ow_mode.h), advanced once per simulated frame, saved and hashed with the rest of
// g_ow, so rollback and the online hash cover it.
#include <stdint.h>
#include <stdbool.h>

enum { kOwDayFrames = 60 * 60 * 10 };  // A 10-minute day at 60 fps.

// 0..99: the percent through the day the clock is at (integer math; the clock wraps).
int OwDayPhase(uint32_t clock);
// True from frame 0.6*kOwDayFrames to the end of the day, i.e. while the phase is 60..99;
// the rest of the day (phase 0..59) is day.
bool OwIsNight(uint32_t clock);
// How far the stars are out: 0 by day, rising through dusk, 255 all night, back to 0 before the end of dawn.
int OwStarlight(uint32_t clock);

#endif
