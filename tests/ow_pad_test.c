#include "test.h"
#include "ow_aim.h"
#include "ow_pad.h"
#include <string.h>

static uint8_t g_solid[32][32];
static bool Blocks(int x, int y) { return x < 0 || y < 0 || x >= 32 || y >= 32 || g_solid[y][x]; }

// Every picture pixel of a tile drawn at `zoom` percent must point back at that tile, the way main.c draws it.
static bool PointerRoundTrip(int width, int pct) {
	int zoom = 224 * (100 - pct) * 256 / (2 * pct);
	double s = (224 + 2 * (zoom / 256.0)) / 224;
	for (int x = 0; x < width; x++) {
		int sx, sy;
		OwCanvasToScreen(width, zoom, x - (width - 256) / 2, 100, &sx, &sy);
		double nx = (x + 0.5) * s - (width * s - 256) / 2;  // CopyCoopPixels' sample point.
		if (sx > nx || sx + 1 <= nx - 1e-9)
			return false;
	}
	for (int y = 0; y < 224; y++) {
		int sx, sy;
		OwCanvasToScreen(width, zoom, 0, y, &sx, &sy);
		double ny = (y + 0.5) * s - zoom / 256.0;
		if (sy > ny || sy + 1 <= ny - 1e-9)
			return false;
	}
	for (int cam = 0; cam < 16; cam++)
		for (int ty = -4; ty < 18; ty++)
			for (int tx = -12; tx < 28; tx++) {
				int x, y, sx, sy;
				OwScreenToCanvas(width, zoom, tx * 16 + 8 - cam, ty * 16 + 8 - cam, &x, &y);
				OwCanvasToScreen(width, zoom, x, y, &sx, &sy);
				if (OwTileOf(sx + cam) != tx || OwTileOf(sy + cam) != ty)
					return false;
			}
	return true;
}

static int Run(void) {
	// Packing: every field survives, and any bytes from the network read as a valid record.
	uint8_t b[kOwPadBytes];
	OwPad p = { kOwActBreak | kOwActDrop | kOwActAim, 8, 33, -127, 5, 64, 1, 224 }; OwPad q;
	OwPadWrite(b, &p); q = OwPadRead(b); CHECK(!memcmp(&p, &q, sizeof(p)));
	CHECK(sizeof(OwPad) == kOwPadBytes);  // Compared and hashed as bytes: no padding.
	memset(b, 0xff, sizeof(b)); q = OwPadRead(b);
	CHECK(q.act == (kOwActButtons | kOwActAim) && q.slot == 0 && q.ax == -1);
	b[0] = kOwActPlace; q = OwPadRead(b); CHECK(q.act == kOwActPlace && q.ax == 0 && q.ay == 0);
	q = OwPadFromScript(0x80 | kPadBreak | 3 * kPadSlot); CHECK(q.act == kOwActBreak && q.slot == 3);

	// Reach: 5 tiles straight, not 6; a circle.
	CHECK(OwInReach(5, 0) && OwInReach(-5, 0) && OwInReach(0, 5) && OwInReach(4, 3) && OwInReach(5, 2));
	CHECK(!OwInReach(6, 0) && !OwInReach(0, -6) && !OwInReach(4, 4) && !OwInReach(-127, 127));

	// Pointer to tile at every zoom, native and widescreen.
	CHECK(OwTileOf(-1) == -1 && OwTileOf(0) == 0 && OwTileOf(15) == 0 && OwTileOf(16) == 1 && OwTileOf(-17) == -2);
	int pcts[] = {100, 75, 66, 50}; int widths[] = {256, 342, 398, 448};
	for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) CHECK(PointerRoundTrip(widths[k], pcts[i]));

	// Right stick: dead zone leaves the aim in front; full tilt is the edge of the reach.
	// Ticket 192: the owner's example. Right: two ahead. Turned left: still two ahead. Up. Turned right again.
	OwSelector s = {.ahead = 1};
	OwSelectorStep(&s, 3000, -3000, true); CHECK(s.ahead == 1 && !s.down);
	OwSelectorStep(&s, 32767, 0, true); OwSelectorStep(&s, 0, 0, true); CHECK(s.ahead == 2 && !s.down);
	OwSelectorStep(&s, 0, 0, false); CHECK(s.ahead == 2);
	OwSelectorStep(&s, 200, -32768, false); OwSelectorStep(&s, 0, 0, false); CHECK(s.ahead == 2 && s.down == -1);
	OwSelectorStep(&s, 32767, 0, false); CHECK(s.ahead == 1);  // To the right is back towards them.
	for (int i = 0; i < kSelectorDelay - 1; i++) OwSelectorStep(&s, 32767, 0, false);
	CHECK(s.ahead == 1);
	for (int i = 0; i < 100; i++) OwSelectorStep(&s, 32767, 0, false);
	CHECK(s.ahead == -kOwStepReach && s.down == -1);
	memset(&q, 0, sizeof(q)); OwPadSelector(&q, &s);
	CHECK((q.act & kOwActAim) && (q.half_hi & kOwPadStepped) && q.ax == -2 && q.ay == -1);
	int tx, ty;
	OwAimStepped(100, 200, 1, 2, -1, &tx, &ty); CHECK(tx == 8 && ty == 13);
	OwAimStepped(100, 200, 0, 2, -1, &tx, &ty); CHECK(tx == 4 && ty == 13);
	OwAimStepped(100, 200, 0, 0, 99, &tx, &ty); CHECK(tx == 6 && ty == 16);

	// Line of sight from a player standing on solid ground at row 11, eyes at (8, 10).
	for (int y = 11; y < 32; y++) memset(g_solid[y], 1, 32);
	int px = 8 * 16 + 8; int py = 10 * 16 + 8;
	CHECK(OwAimVisible(px, py, 10, 11, Blocks) && OwAimVisible(px, py, 13, 11, Blocks));  // Surface blocks.
	CHECK(OwAimVisible(px, py, 8, 11, Blocks) && OwAimVisible(px, py, 8, 10, Blocks));
	CHECK(!OwAimVisible(px, py, 8, 13, Blocks) && !OwAimVisible(px, py, 10, 12, Blocks));  // Buried.
	g_solid[10][10] = 1; CHECK(OwAimVisible(px, py, 10, 10, Blocks) && !OwAimVisible(px, py, 11, 10, Blocks));  // Behind a block.
	g_solid[11][8] = 0; CHECK(OwAimVisible(px, py, 8, 12, Blocks));  // Dug open.

	// Ticket 215: 1-4 players with 0-4 controllers.
	for (int players = 1; players <= 4; players++)
		for (int n = 0; n <= 4; n++) {
			int pads[4];
			CHECK(OwPadSeats(players, (1u << n) - 1, pads) == (n + 1 >= players));
			CHECK(pads[0] == (n < players ? kOwKeyboard : 0));
			for (int p = 1; p < players; p++) {
				int want = n < players ? p - 1 : p;
				CHECK(pads[p] == (want < n ? want : kOwMissingPad));
			}
		}
	int gap[4];
	CHECK(OwPadSeats(2, 1 << 1 | 1 << 3, gap) && gap[0] == 1 && gap[1] == 3);
	return 0;
}

TEST_MAIN(
	if (Run()) return 1;
)
