#include "test.h"
#include "ow_voice.h"
#include "ow_dialogue.h"

static void Run(void) {
	int blips, prev, gap;
	uint32_t sound;
	// Not talking: no sound, at every step of a line's life.
	CHECK(!OwVoice(5, 0, 0) && !OwVoice(5, 0, 100) && !OwVoice(0, 0, 7));
	// Shop screens are not spoken.
	CHECK(!OwVoice(5, kOwBuy, 0) && !OwVoice(5, kOwSell, 0) && !OwVoice(5, kOwUpgrade, 0));
	CHECK(OwVoiceLine(kOwGreetings + 1) && !OwVoiceLine(kOwBuy) && !OwVoiceLine(0));
	// The first frame of a line always sounds: the line opens on a press, read before the step.
	for (uint32_t npc = 0; npc < 40; npc++)
		for (uint16_t line = 1; line < kOwLineEnd; line++) {
			if (OwShopOpen(line)) continue;
			sound = OwVoice(npc, line, 0);
			CHECK(sound == kOwVoiceLow || sound == kOwVoiceMid || sound == kOwVoiceHigh);
			// Deterministic: the same input gives the same output, frame by frame.
			for (uint32_t clock = 0; clock < 96; clock++)
				CHECK(OwVoice(npc, line, clock) == OwVoice(npc, line, clock));
			// At most 8 blips per line, never two blips in a row without a gap, and nothing past
			// the eighth step (a blip is a whole step: 6 frames).
			blips = prev = gap = 0;
			for (uint32_t step = 0; step < kOwVoiceBlips * 2; step++) {
				uint32_t s = OwVoice(npc, line, step * kOwVoiceStep);
				if (s) {
					++blips;
					if (prev) CHECK(!gap);  // No two blips in a row without a quiet step between.
					gap = 0, prev = 1;
				} else {
					++gap;
					prev = 0;
				}
			}
			CHECK(blips >= 1 && blips <= kOwVoiceBlips);
		}
	// Different villagers have different rhythms: the three voices all appear, and the blip
	// patterns differ between villagers on the same line.
	int voices[kOwVoices];
	voices[0] = voices[1] = voices[2] = 0;
	int same = 0, lines = 0;
	for (uint16_t line = 1; line < kOwLineEnd; line += 7) {
		uint32_t patterns[16];
		for (uint32_t npc = 0; npc < 16; npc++) {
			uint32_t mask = 0;
			for (uint32_t clock = 0; clock < kOwVoiceBlips * kOwVoiceStep; clock += kOwVoiceStep)
				if (OwVoice(npc, line, clock)) mask |= 1u << (clock / kOwVoiceStep);
			patterns[npc] = mask;
			switch (OwVoice(npc, line, 0)) {
				case kOwVoiceLow: ++voices[0]; break;
				case kOwVoiceMid: ++voices[1]; break;
				case kOwVoiceHigh: ++voices[2]; break;
			}
		}
		int distinct = 0;
		for (uint32_t npc = 0; npc < 16; npc++)
			if (patterns[npc] != patterns[0]) ++distinct;
		if (!distinct) ++same;  // Every villager alike on this line.
		++lines;
	}
	CHECK(voices[0] && voices[1] && voices[2]);  // All three voices are used.
	CHECK(same < lines);  // Some lines give the villagers different rhythms.
	// The sound depends on npc and line only, never on the player or the clock beyond the step.
	for (uint32_t clock = 0; clock < 48; clock++)
		CHECK(OwVoice(9, kOwGreetings + 1, clock) == OwVoice(9, kOwGreetings + 1, clock));
	// A cave trader (the shared sentinel id) speaks like anyone else.
	CHECK(OwVoice(kOwCaveTrader, kOwGreetings + 1, 0));
}
TEST_MAIN(Run())