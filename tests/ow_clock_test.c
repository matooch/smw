// Ticket 049: day/night clock boundaries, wrap-around and phase. Pure; no game headers.
#include "test.h"
#include "ow_clock.h"

TEST_MAIN(
	// A 10-minute day at 60 fps.
	CHECK(kOwDayFrames == 60 * 60 * 10);
	// Phase: 0 at the start of the day, 99 on its last frame, and it wraps every day.
	CHECK(OwDayPhase(0) == 0);
	CHECK(OwDayPhase(kOwDayFrames - 1) == 99);
	CHECK(OwDayPhase(kOwDayFrames) == 0);
	CHECK(OwDayPhase(2 * kOwDayFrames + 100) == OwDayPhase(100));
	CHECK(OwDayPhase(10 * kOwDayFrames + kOwDayFrames - 1) == 99);
	// Boundaries: day is phase 0..59, night is phase 60..99. The first night frame is
	// exactly 0.6*kOwDayFrames (an integer), the last day frame is one before it.
	CHECK(!OwIsNight(0) && OwDayPhase(0) == 0);
	CHECK(!OwIsNight(21599) && OwDayPhase(21599) == 59);  // Last day frame.
	CHECK(OwIsNight(21600) && OwDayPhase(21600) == 60);   // First night frame.
	CHECK(!OwIsNight(21599) && OwIsNight(21600));
	CHECK(OwIsNight(kOwDayFrames - 1) && OwDayPhase(kOwDayFrames - 1) == 99);  // Last night frame.
	CHECK(!OwIsNight(kOwDayFrames) && OwDayPhase(kOwDayFrames) == 0);          // Wraps back to day.
	// Wrap-around at the day boundary and beyond: the pattern repeats every kOwDayFrames.
	CHECK(OwIsNight(kOwDayFrames + 21600) && !OwIsNight(kOwDayFrames + 21599));
	CHECK(OwIsNight(5 * kOwDayFrames + 30000) && OwDayPhase(5 * kOwDayFrames + 30000) == 83);
	for (uint32_t d = 1; d <= 3; d++)
		for (uint32_t i = 0; i < kOwDayFrames; i += 97)
			CHECK(OwDayPhase(d * kOwDayFrames + i) == OwDayPhase(i) && OwIsNight(d * kOwDayFrames + i) == OwIsNight(i));
	// Every frame of one day: the phase is the exact percent through the day, and night is
	// exactly phase >= 60 (day 0..59%, night 60..99%).
	for (uint32_t i = 0; i < kOwDayFrames; i++) {
		CHECK(OwDayPhase(i) == (int)(i * 100u / kOwDayFrames));
		CHECK(OwIsNight(i) == (OwDayPhase(i) >= 60));
	}
	// A uint32_t clock near its maximum still takes the phase of its position in the day.
	CHECK(OwDayPhase(UINT32_MAX) == OwDayPhase(UINT32_MAX % kOwDayFrames));
	// Stars: none by day, all out through the night, and no jump in between.
	CHECK(!OwStarlight(0) && !OwStarlight(18000) && OwStarlight(21600) == 255 && OwStarlight(32399) == 255);
	CHECK(!OwStarlight(kOwDayFrames - 360) && !OwStarlight(kOwDayFrames - 1));
	for (uint32_t i = 0; i < kOwDayFrames; i++) {
		int step = OwStarlight(i + 1) - OwStarlight(i);
		CHECK(step >= -1 && step <= 1);
	}
)
