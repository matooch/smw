#include "test.h"
#include "ow_hp.h"
#include "ow_save.h"
#include <stdlib.h>
#include <string.h>

static OwSaveData a, b;
static uint8_t buf[kOwSaveMax];

int main(void) {
	a.seed = 1234, a.window_x0 = 256, a.window_y0 = 105, a.xpos = 300, a.ypos = 0x1c0;
	a.inv[0].item[0] = 2, a.inv[0].count[0] = 99, a.inv[0].selected = 3, a.inv[3].item[31] = 1, a.inv[3].count[31] = 7;
	a.inv[1].open = 1, a.inv[1].cursor = 9;  // Transient: not saved.
	a.inv[2].item[4] = 32, a.inv[2].count[4] = 5, a.inv[2].item[5] = 48, a.inv[2].count[5] = 1;  // Review 036: crafted items save.
	a.inv[0].equip = kOwItemFlower, a.hp[1] = 13, a.hp[2] = kOwMaxHp;  // Ticket 029: equip and hp are saved.
	a.clock = 30000;  // Ticket 049: the day/night clock is saved (version 3).
	a.edits.count = 3;
	a.edits.e[0] = (OwEdit){ 5, 10, 0, 0 }, a.edits.e[1] = (OwEdit){ 5, 11, 3, 0 }, a.edits.e[2] = (OwEdit){ 2000, 400, 13, 0 };  // Row 400: a world row, past 255.
	size_t n = OwSaveSerialise(&a, buf, sizeof(buf));
	CHECK(n == 5 + 1 + 8 + 8 + 4 + 4 * 67 + 4 + 15 + 4);
	CHECK(OwSaveSerialise(&a, buf, n - 1) == 0);
	CHECK(OwSaveParse(buf, n, 1234, &b) == NULL);
	CHECK(b.seed == 1234 && b.window_x0 == 256 && b.window_y0 == 105 && b.xpos == 300 && b.ypos == 0x1c0);
	CHECK(b.clock == 30000);  // Ticket 049: the clock round trips.
	CHECK(b.inv[0].item[0] == 2 && b.inv[0].count[0] == 99 && b.inv[0].selected == 3 && b.inv[3].count[31] == 7 && !b.inv[1].open && !b.inv[1].cursor);
	CHECK(b.inv[0].equip == kOwItemFlower && b.hp[0] == 0 && b.hp[1] == 13 && b.hp[2] == kOwMaxHp && b.hp[3] == 0);  // v2 round trip.
	CHECK(b.edits.count == 3 && !memcmp(b.edits.e, a.edits.e, 3 * sizeof(OwEdit)));
	// Same data, same bytes.
	uint8_t again[kOwSaveMax];
	CHECK(OwSaveSerialise(&b, again, sizeof(again)) == n && !memcmp(buf, again, n));
	// Rejections: wrong seed, every truncation, trailing byte, any single flipped byte, version, empty.
	CHECK(OwSaveParse(buf, n, 99, &b) != NULL);
	for (size_t i = 0; i < n; i++) CHECK(OwSaveParse(buf, i, 1234, &b) != NULL);
	CHECK(OwSaveParse(buf, n + 1, 1234, &b) != NULL);
	for (size_t i = 0; i < n; i++) { buf[i] ^= 0x40; CHECK(OwSaveParse(buf, n, 1234, &b) != NULL); buf[i] ^= 0x40; }
	CHECK(OwSaveParse(NULL, 0, 1234, &b) != NULL);
	// A valid checksum over bad contents (unsorted edits) is still refused.
	a.edits.e[1] = (OwEdit){ 5, 9, 3, 0 };
	n = OwSaveSerialise(&a, buf, sizeof(buf));
	CHECK(OwSaveParse(buf, n, 1234, &b) != NULL);
	// Ticket 102: a version 1-3 file (the old generator's world) is refused with its own reason; 5 is unknown.
	{
		uint8_t old[kOwSaveMax];
		memcpy(old, buf, n);
		for (int v = 1; v <= 3; v++) {
			old[5] = (uint8_t)v;
			const char *why = OwSaveParse(old, n, 1234, &b);
			CHECK(why && strstr(why, "older version"));
		}
		old[5] = 5;
		CHECK(OwSaveParse(old, n, 1234, &b) && strstr(OwSaveParse(old, n, 1234, &b), "unknown"));
		a.edits.e[1] = (OwEdit){ 5, 11, 3, 0 };
		n = OwSaveSerialise(&a, buf, sizeof(buf));
		a.window_y0 = 600;  // Past the world's last window row.
		n = OwSaveSerialise(&a, buf, sizeof(buf));
		CHECK(OwSaveParse(buf, n, 1234, &b) != NULL);
		a.window_y0 = 105;
	}
	// A full store fits kOwSaveMax and round-trips.
	static OwSaveData full;
	full.seed = 7, full.edits.count = kOwMaxEdits;
	for (uint32_t i = 0; i < kOwMaxEdits; i++) full.edits.e[i] = (OwEdit){ (uint16_t)(i / 27), (uint16_t)(i % 27 + 300), (uint8_t)(i % 16), 0 };
	n = OwSaveSerialise(&full, buf, sizeof(buf));
	CHECK(n == kOwSaveMax && OwSaveParse(buf, n, 7, &b) == NULL && b.edits.count == kOwMaxEdits);
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
