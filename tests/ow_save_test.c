#include "test.h"
#include "ow_hp.h"
#include "ow_save.h"
#include <stdlib.h>
#include <string.h>

static OwSaveData a, b;
static uint8_t buf[kOwSaveMax];

int main(void) {
	a.seed = 1234, a.window_x0 = 256, a.xpos = 300, a.ypos = 0x1c0;
	a.inv[0].item[0] = 2, a.inv[0].count[0] = 99, a.inv[0].selected = 3, a.inv[3].item[31] = 1, a.inv[3].count[31] = 7;
	a.inv[1].open = 1, a.inv[1].cursor = 9;  // Transient: not saved.
	a.inv[2].item[4] = 32, a.inv[2].count[4] = 5, a.inv[2].item[5] = 48, a.inv[2].count[5] = 1;  // Review 036: crafted items save.
	a.inv[0].equip = kOwItemFlower, a.hp[1] = 13, a.hp[2] = kOwMaxHp;  // Ticket 029: equip and hp are saved.
	a.clock = 30000;  // Ticket 049: the day/night clock is saved (version 3).
	a.edits.count = 3;
	a.edits.e[0] = (OwEdit){ 5, 10, 0 }, a.edits.e[1] = (OwEdit){ 5, 11, 3 }, a.edits.e[2] = (OwEdit){ 2000, 26, 2 };
	size_t n = OwSaveSerialise(&a, buf, sizeof(buf));
	CHECK(n == 5 + 1 + 8 + 6 + 4 + 4 * 67 + 4 + 12 + 4);
	CHECK(OwSaveSerialise(&a, buf, n - 1) == 0);
	CHECK(OwSaveParse(buf, n, 1234, &b) == NULL);
	CHECK(b.seed == 1234 && b.window_x0 == 256 && b.xpos == 300 && b.ypos == 0x1c0);
	CHECK(b.clock == 30000);  // Ticket 049: v3 round trip.
	CHECK(b.inv[0].item[0] == 2 && b.inv[0].count[0] == 99 && b.inv[0].selected == 3 && b.inv[3].count[31] == 7 && !b.inv[1].open && !b.inv[1].cursor);
	CHECK(b.inv[0].equip == kOwItemFlower && b.hp[0] == 0 && b.hp[1] == 13 && b.hp[2] == kOwMaxHp && b.hp[3] == 0);  // v2 round trip.
	CHECK(b.edits.count == 3 && !memcmp(b.edits.e, a.edits.e, 12));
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
	a.edits.e[1] = (OwEdit){ 5, 9, 3 };
	n = OwSaveSerialise(&a, buf, sizeof(buf));
	CHECK(OwSaveParse(buf, n, 1234, &b) != NULL);
	// Ticket 029: a version 1 file, written by hand here, parses with equip 0 and full HP.
	{
		uint8_t v1[kOwSaveMax];
		uint8_t *q = v1;
		memcpy(q, "SMWOW", 5), q[5] = 1;
		for (int i = 0; i < 8; i++) q[6 + i] = (uint8_t)((uint64_t)1234 >> 8 * i);
		q[14] = 0, q[15] = 1;     // window_x0 256
		q[16] = 0x2c, q[17] = 1;  // xpos 300
		q[18] = 0xc0, q[19] = 1;  // ypos 448
		memset(q + 20, 0, 4 * 65);
		q[20] = 2, q[52] = 99;  // Player 0 slot 0: 99 dirt (version 1: no equip/hp bytes).
		q += 20 + 4 * 65;
		q[0] = 1, q[1] = q[2] = q[3] = 0;   // One edit.
		q[4] = 5, q[5] = 0, q[6] = 10, q[7] = 0;  // (x 5, y 10, tile 0): x is a little-endian u16.
		q += 8;
		uint32_t h = 2166136261u;
		for (size_t i = 0; i < (size_t)(q - v1); i++) h = (h ^ v1[i]) * 16777619u;
		for (int i = 0; i < 4; i++) q[i] = (uint8_t)(h >> 8 * i);  // Little-endian FNV-1a.
		size_t v1n = (size_t)(q - v1) + 4;
		CHECK(OwSaveParse(v1, v1n, 1234, &b) == NULL);
		CHECK(b.seed == 1234 && b.window_x0 == 256 && b.xpos == 300 && b.ypos == 448);
		CHECK(b.inv[0].item[0] == 2 && b.inv[0].count[0] == 99 && b.edits.count == 1 && b.edits.e[0].x == 5 && b.edits.e[0].y == 10);
		for (int i = 0; i < 4; i++) CHECK(!b.inv[i].equip && b.hp[i] == 20);
	}
	// Ticket 049: a version 2 file, written by hand here, parses with clock 0.
	{
		uint8_t v2[kOwSaveMax];
		uint8_t *q = v2;
		memcpy(q, "SMWOW", 5), q[5] = 2;
		for (int i = 0; i < 8; i++) q[6 + i] = (uint8_t)((uint64_t)1234 >> 8 * i);
		q[14] = 0, q[15] = 1;     // window_x0 256
		q[16] = 0x2c, q[17] = 1;  // xpos 300
		q[18] = 0xc0, q[19] = 1;  // ypos 448; no clock bytes before the inventories.
		memset(q + 20, 0, 4 * 67);
		q[20] = 2, q[52] = 99;       // Player 0 slot 0: 99 dirt.
		q[20 + 65] = kOwItemFlower;  // Player 0 equip (version 2 has equip and hp).
		q += 20 + 4 * 67;
		q[0] = 1, q[1] = q[2] = q[3] = 0;   // One edit.
		q[4] = 5, q[5] = 0, q[6] = 10, q[7] = 0;  // (x 5, y 10, tile 0): x is a little-endian u16.
		q += 8;
		uint32_t h = 2166136261u;
		for (size_t i = 0; i < (size_t)(q - v2); i++) h = (h ^ v2[i]) * 16777619u;
		for (int i = 0; i < 4; i++) q[i] = (uint8_t)(h >> 8 * i);  // Little-endian FNV-1a.
		size_t v2n = (size_t)(q - v2) + 4;
		CHECK(OwSaveParse(v2, v2n, 1234, &b) == NULL);
		CHECK(b.seed == 1234 && b.clock == 0 && b.inv[0].equip == kOwItemFlower && b.hp[0] == 0 && b.edits.count == 1);
	}
	// A full store fits kOwSaveMax and round-trips.
	static OwSaveData full;
	full.seed = 7, full.edits.count = kOwMaxEdits;
	for (uint32_t i = 0; i < kOwMaxEdits; i++) full.edits.e[i] = (OwEdit){ (uint16_t)(i / 27), (uint8_t)(i % 27), (uint8_t)(i % 4) };
	n = OwSaveSerialise(&full, buf, sizeof(buf));
	CHECK(n == kOwSaveMax && OwSaveParse(buf, n, 7, &b) == NULL && b.edits.count == kOwMaxEdits);
	if (g_fail) { printf("%d failed\n", g_fail); return 1; }
	puts("ok");
	return 0;
}
