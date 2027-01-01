#include "test.h"
#include "ow_look.h"
#include "ow_pad.h"

static void Run(void) {
	for (int ch = 0; ch < kLookCharacters; ch++)
		for (int color = 0; color < kLookColors; color++) {
			uint8_t look = OwLookMake(ch, color);
			CHECK(look && OwLookCharacter(look) == ch && OwLookColor(look) == color);
			// A look travels in the hotbar's place and arrives as it was sent.
			uint8_t b[kOwPadBytes];
			OwPad pad = {.slot = kOwPadLook | look};
			OwPadWrite(b, &pad);
			CHECK(OwPadRead(b).slot == pad.slot);
		}
	uint8_t bad[kOwPadBytes] = {0, kOwPadLook};
	CHECK(OwPadRead(bad).slot == 0);
	bad[1] = kOwPadLook | (kLooks + 1);
	CHECK(OwPadRead(bad).slot == 0);
	for (int i = 0; i <= kExtras; i++) {
		bad[1] = kOwPadExtra + i;
		CHECK(OwPadRead(bad).slot == (i == kExtras ? 0 : bad[1]));
	}
	// Mario's hat turns blue, light stays lighter than dark, and his skin and the yellow stay.
	const uint16_t mario[10] = {0x635f, 0x581d, 0x000a, 0x391f, 0x44c4, 0x4e08, 0x6770, 0x30b6, 0x35df, 0x03ff};
	uint16_t out[10];
	OwLookRecolor(out, mario, 0, false, 6);
	CHECK((out[3] >> 10) > (out[3] & 31) && (out[3] >> 10) > (out[7] >> 10) && (out[7] >> 10) > (out[2] >> 10));
	CHECK(out[0] == mario[0] && out[8] == mario[8] && out[9] == mario[9]);
	OwLookRecolor(out, mario, 0, false, 0);
	for (int i = 0; i < 10; i++) CHECK(out[i] == mario[i]);
}

TEST_MAIN(Run())
