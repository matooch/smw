#include <string.h>
#include "test.h"
#include "ow_armor.h"

// A made-up head: hat (9) with outline (8), a visor (2), a face (6), a shirt (9) and a raised hand (1).
static const char *const kMan[] = {
	"..88888...1", ".8999998..1", "8999999981.", ".2222222222", ".666666....", ".666666....", ".666666....", ".666666....",
	".666666....", ".666666....", "..99999....", "..99999....",
};

static void Run(void) {
	static OwArmorPic p;
	uint32_t colors[16];
	for (int i = 0; i < 16; i++) colors[i] = 0x010101 * i;
	for (int y = 0; y < 12; y++)
		for (int x = 0; x < 11; x++)
			if (kMan[y][x] != '.') p.ink[20 + y][20 + x] = kMan[y][x] - '0';
	for (int head = 0; head < 3; head++)
		for (int tier = 0; tier <= kArmorTiers; tier++) {
			OwArmorDress(&p, head, true, tier, 0, colors, 0);  // Must stay in bounds for any head.
			OwArmorDress(&p, head, true, 0, tier, colors, 0);
		}
	OwArmorDress(&p, kArmorMario, true, 1, 0, colors, 0);
	CHECK(p.rgb[21][23] >> 24 == 0xff && p.rgb[22][20] == 0xff161222);  // The hat and its outline.
	CHECK(p.rgb[23][23] && !p.rgb[24][23] && !p.rgb[30][23]);           // Brow band; no face, no shirt.
	CHECK(!p.rgb[20][30] && p.rgb[19][24]);                             // The hand stays; a crest on top.
	OwArmorDress(&p, kArmorMario, true, 0, 5, colors, 0);
	CHECK(!p.rgb[21][23] && p.rgb[30][23] && p.rgb[31][26]);
	uint32_t plain = p.rgb[31][26];
	OwArmorDress(&p, kArmorMario, true, 0, 5, colors, 0x00ff00);
	CHECK(p.rgb[31][26] != plain && (p.rgb[31][26] >> 8 & 255) > (plain >> 8 & 255));  // A chosen color shows in the metal.
	// At the picture's edges, and nobody there.
	memset(p.ink, 9, sizeof(p.ink));
	OwArmorDress(&p, kArmorMario, true, 3, 3, colors, 0);
	memset(p.ink, 0, sizeof(p.ink));
	OwArmorDress(&p, kArmorToad, true, 3, 3, colors, 0);
	for (int i = 0; i < kArmorSize * kArmorSize; i++) CHECK(!p.rgb[i / kArmorSize][i % kArmorSize]);
}

TEST_MAIN(Run())
