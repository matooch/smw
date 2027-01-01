// Ticket 084: the boss framework and Bramblebrow (BOSSES.md 1.3, 1.4, 1.7, 2.8).
#include <stdlib.h>
#include <string.h>
#include "../src/ow_boss.h"
#include "test.h"

static const OwArena kArena = {1000, 1027, 999, 1028, 987, 999, 989, 100, 8};

static void See(OwBoss *b, int p, int x) { b->px[p] = x, b->py[p] = 0, b->away[p] = 0; }

// Starts a fight with the players of the mask, standing at the given x, up to the first Walk.
static void Start(OwBoss *b, int mask, int x) {
	OwBossBegin(b, kOwBossBramblebrow, 1, &kArena);
	for (int i = 0; i < 2000 && b->state != kBossWalk; i++) {
		for (int p = 0; p < 4; p++)
			if (mask >> p & 1) See(b, p, b->state == kBossCountdown ? -100 : x);
		OwBossStep(b);
	}
}

static void Run(OwBoss *b, int state) {  // To frame 0 of the state, or 3000 frames.
	for (int i = 0; i < 3000 && b->state != state; i++) {
		for (int p = 0; p < 4; p++) b->away[p] = 0;
		OwBossStep(b);
	}
	CHECK(b->state == state);
}

static void Leap(void) {
	CHECK(OwBossLeapY(24, false) == -54 * 16 && OwBossLeapY(48, false) == 0);
	CHECK(OwBossLeapY(20, true) == -600 && OwBossLeapY(40, true) == 0);
	OwBoss b;
	Start(&b, 1, 430);
	b.body[0].x = 100 * 16;
	Run(&b, kBossLeap);
	int x = b.body[0].x;
	int top = 0, frames = 0;
	while (b.state == kBossLeap && frames < 100) {
		See(&b, 0, 430), OwBossStep(&b), frames++;
		if (b.body[0].y < top) top = b.body[0].y;
	}
	CHECK(frames == 48 && top == -54 * 16 && b.body[0].y == 0);
	CHECK(b.body[0].x - x == 120 * 16);  // At most 120 px far.
	See(&b, 0, 430);
	OwBossStep(&b);
	CHECK(b.shot[0].life == 64 && b.shot[1].life == 64);
	int from = b.shot[1].x;
	for (int i = 0; i < 63; i++) See(&b, 0, 430), OwBossStep(&b);
	CHECK(b.shot[1].x - from == 126 && b.shot[1].life == 1);  // 8 tiles in 64 frames.
}

static void Spots(void) {
	for (int players = 1; players <= 4; players++) {
		OwBoss b;
		int mask = (1 << players) - 1;
		Start(&b, mask, 200);
		Run(&b, kBossTremble);
		CHECK(b.spots == 2 + players / 2);  // +0, +1, +1, +2.
		for (int i = 0; i < b.spots; i++) {
			CHECK(b.spot[i] >= 16 && b.spot[i] <= 432 && abs(b.spot[i] - 200) >= 32);
			for (int j = 0; j < i; j++) CHECK(abs(b.spot[i] - b.spot[j]) >= 24);
		}
	}
	OwBoss b;
	Start(&b, 1, 200);
	b.minions = 5;
	Run(&b, kBossTremble);
	CHECK(b.spots == 1);  // Never more than 6 alive.
}

static void Hits(void) {
	static const int kHp[4] = {24, 38, 52, 67};
	for (int n = 1; n <= 4; n++) CHECK(OwBossHp(24, n) == kHp[n - 1]);
	OwBoss b;
	Start(&b, 3, 60);
	CHECK(b.hp == 38 && b.hp_max == 38 && b.players == 3);
	CHECK(OwBossHit(&b, 2, 0, 2, false) == 0);  // Not in the fight.
	CHECK(OwBossHit(&b, 0, 0, 3, false) == 1);  // Awake: half, rounded down.
	CHECK(OwBossHit(&b, 0, 0, 3, false) == 0);  // Waiting.
	CHECK(OwBossHit(&b, 1, 0, 1, false) == 1);  // At least 1.
	Run(&b, kBossLand);
	b.hit_wait[0] = kBossAwakeWait;
	Run(&b, kBossStun);
	CHECK(b.hit_wait[0] <= kBossHitWait);  // A late awake hit does not cost the opening.
	b.hit_wait[0] = b.hit_wait[1] = 0;
	CHECK(OwBossHit(&b, 0, 0, 10, true) == 10 && b.hit_wait[0] == 20);
	CHECK(OwBossHit(&b, 1, 0, 10, true) == 0);  // One bomb per party per 90 frames.
	CHECK(OwBossHit(&b, 1, 0, 2, false) == 2);
	b.hit_wait[0] = b.hit_wait[1] = 0;
	OwBossHit(&b, 0, 0, 1, false);
	b.away[0] = b.away[1] = 0;
	OwBossStep(&b);
	CHECK(b.state == kBossStun);  // Player 1 still has a hit to land.
	OwBossHit(&b, 1, 0, 1, false);
	OwBossStep(&b);
	CHECK(b.state == kBossWalk);  // The opening ends early.
}

static void Phases(void) {
	OwBoss b;
	Start(&b, 1, 60);
	b.hp = 17;
	Run(&b, kBossCall), Run(&b, kBossWalk);
	CHECK(b.phase == 0);
	b.hp = 16;
	CHECK(b.phase == 0);  // Not before the attack is over.
	Run(&b, kBossStun), Run(&b, kBossWalk);
	CHECK(b.phase == 1);
	static const int kOrder[] = {kBossCrouch, kBossTremble, kBossScrape, kBossTremble, kBossCrouch};
	for (int i = 0; i < 5; i++) {
		Run(&b, kOrder[i]);
		CHECK(b.attacks == 3 + i);
		if (i < 4) Run(&b, kBossWalk);
	}
	b.hp = 8;
	Run(&b, kBossStun);
	int x = b.body[0].x;
	Run(&b, kBossSplit);
	CHECK(b.phase == 2 && !OwBossHalves(&b));
	b.hit_wait[0] = 0;
	CHECK(OwBossHit(&b, 0, 0, 2, false) == 0);  // Safe while he splits.
	Run(&b, kBossWalk);
	CHECK(OwBossHalves(&b) && b.body[1].x - b.body[0].x == 48 * 16 && !b.body[0].y && !b.body[1].y);
	CHECK(abs((b.body[0].x + b.body[1].x) / 2 - x) <= 16 * 16);
	Run(&b, kBossStun);
	int half = b.step & 1;
	CHECK(OwBossFlags(&b, half) == kBossOpen && !OwBossFlags(&b, !half));
	b.hit_wait[0] = 0;
	CHECK(OwBossHit(&b, 0, !half, 2, false) == 1);
	b.hit_wait[0] = 0;
	CHECK(OwBossHit(&b, 0, half, 2, false) == 2);
	Run(&b, kBossWalk);
	CHECK((b.step & 1) == !half);  // They take turns.
}

static void Charge(void) {
	OwBoss b;
	Start(&b, 1, 430);
	b.hp = 16;
	Run(&b, kBossScrape);
	b.body[0].x = 100 * 16;
	b.body[0].dir = 1;
	Run(&b, kBossCharge);
	int frames = 0;
	for (; b.state == kBossCharge && frames < 300; frames++) See(&b, 0, 20), OwBossStep(&b);  // Behind him: he never turns.
	CHECK(b.state == kBossDizzy && b.body[0].x == (448 - 24) * 16 && frames < 200);
}

static void Ends(void) {
	OwBoss b;
	OwBossBegin(&b, kOwBossBramblebrow, 1, &kArena);
	for (int i = 0; i < 300; i++) OwBossStep(&b);
	CHECK(!b.kind);  // Nobody came.
	Start(&b, 3, 60);
	b.dead = 1;
	b.away[1] = 0;
	OwBossStep(&b);
	CHECK(b.state == kBossWalk && b.target == 1);
	for (int i = 0; i < kBossGoneFrames; i++) OwBossStep(&b);  // Player 1 isn't seen any more.
	CHECK(b.state == kBossWipe);
	for (int i = 0; i < kBossWipeFrames; i++) OwBossStep(&b);
	CHECK(!b.kind);
	Start(&b, 1, 60);
	b.hp = 1;
	b.body[0].y = -500;
	CHECK(OwBossHit(&b, 0, 0, 2, false) == 1 && b.state == kBossBeaten && OwBossHalves(&b));
	b.dead = 1;  // The last player falls on the same frame: still a win.
	for (int i = 0; i < 149; i++) OwBossStep(&b);
	CHECK(b.state == kBossBeaten && !b.body[0].y && b.body[0].x != b.body[1].x);
	OwBossStep(&b);
	CHECK(!b.kind);
}

static void StockRoom(void) {  // Ticket 084b: his own room fights; the framework keeps count.
	OwBoss b;
	OwBossBegin(&b, kOwBossLemmy, 4, &kArena);
	for (int i = 0; i < kBossCountdownFrames; i++) See(&b, 0, -100), See(&b, 1, -100), OwBossStep(&b);
	CHECK(b.state == kBossIntro && b.players == 3 && !OwBossThirds(&b));
	for (int i = 0; i < 40; i++) b.away[0] = b.away[1] = 30, OwBossStep(&b);
	CHECK(!b.timer);  // The room is still loading.
	for (int i = 0; i < 120; i++) See(&b, 0, 9999), See(&b, 1, 9999), OwBossStep(&b);
	CHECK(b.state == kBossWalk && b.hp == 128);  // Wherever they are in it, nobody has left.
	b.hp = 86;
	CHECK(OwBossThirds(&b) == 0);
	CHECK(OwBossHit(&b, 0, 0, 1, false) == 1 && OwBossThirds(&b) == 1);
	b.hp = 1;
	CHECK(OwBossThirds(&b) == 2);
	CHECK(OwBossHit(&b, 1, 0, 8, false) == 1 && OwBossThirds(&b) == 3 && b.state == kBossBeaten);
	for (int i = 0; i < 1000; i++) See(&b, 0, 0), OwBossStep(&b);
	CHECK(!b.kind);  // Over even if the room never says so.
	OwBossBegin(&b, kOwBossLemmy, 4, &kArena);
	for (int i = 0; i < 600; i++) See(&b, 0, -100), OwBossStep(&b);
	b.dead = 1;
	for (int i = 0; i < 200; i++) See(&b, 0, -100), OwBossStep(&b);
	CHECK(!b.kind);  // Lost.
}

static void Push(void) {  // BOSSES 3: frames by the players who came in, not by those still alive.
	OwBoss b = {.kind = kOwBossIggy, .players = 1};
	CHECK(OwBossPush(&b, true) == 24 && OwBossPush(&b, false) == 16);
	b.players = 15, b.dead = 8;
	CHECK(OwBossPush(&b, true) == 16 && OwBossPush(&b, false) == 11);
	CHECK(OwBossHp(kOwBossDefs[kOwBossLudwig].hp, 4) == 246 && OwBossHp(kOwBossDefs[kOwBossRoy].hp, 4) == 403);
	CHECK(OwBossBuilt(kOwBossIggy) && OwBossBuilt(kOwBossMorton) && OwBossBuilt(kOwBossRoy) && OwBossBuilt(kOwBossWendy) && OwBossBuilt(kOwBossLarry) && OwBossBuilt(kOwBossBowser) && !OwBossBuilt(kOwBossKinds) && kOwBossDefs[kOwBossIggy].falls == 2 && kOwBossDefs[kOwBossLarry].falls == 3);
}

static void Roof(void) {  // Ticket 084i: his bar counts throws, two or three a third.
	for (int n = 1; n <= 4; n++) {
		OwBoss b;
		OwBossBegin(&b, kOwBossBowser, 0, &kArena);
		for (int i = 0; i < 300; i++) {
			for (int p = 0; p < n; p++) See(&b, p, -100);
			OwBossStep(&b);
		}
		CHECK(b.state == kBossIntro && b.hp == (n > 2 ? 9 : 6) && b.hp_max == b.hp);
		for (int i = 0; i < 200 && b.state != kBossWalk; i++) {
			for (int p = 0; p < n; p++) See(&b, p, 0);
			OwBossStep(&b);
		}
		CHECK(OwBossHit(&b, 0, 0, 1, false) == 1 && OwBossThirds(&b) == 0);
		b.hp = 1, b.hit_wait[0] = 0;
		CHECK(OwBossHit(&b, 0, 0, 1, false) == 1 && b.state == kBossBeaten);
	}
	for (int run = 0; run < 3; run++) {  // Ticket 089d: the ending, once, only after the castle's own fight. 273: and not after a rematch.
		OwBoss b;
		bool real = run == 1;
		OwBossBegin(&b, kOwBossBowser, run ? kOwBowser : 0, &kArena);
		b.again = run == 2;
		b.players = 1, b.state = kBossBeaten, b.timer = 0;
		int frames = 0, seen = 0;
		for (; b.kind && frames < 5000; frames++) {
			See(&b, 0, 0);
			OwBossStep(&b);
			if (OwBossEnding(&b)) CHECK(OwBossEnding(&b) == ++seen);
		}
		CHECK(real ? frames == kEndLeaves && seen == kEndLight + kEndPictures * kEndPicture : frames < kEndLeaves && !seen);
	}
}

// Ticket 269: half speed for 60 frames, then nothing for the rest of the 600; an opening gets no longer than that.
static void Frosted(void) {
	OwBoss b;
	Start(&b, 1, 430);
	b.frost = 0;
	CHECK(OwBossFrost(&b) && OwBossSlowed(&b) && !OwBossFrost(&b));
	int from = b.timer, n = 0;
	for (; OwBossSlowed(&b) && n < 100; n++) See(&b, 0, 430), OwBossStep(&b);
	CHECK(n == 60 && b.state == kBossWalk && b.timer - from >= 29 && b.timer - from <= 31);
	for (; n < 599; n++) {
		See(&b, 0, 430), OwBossStep(&b);
		CHECK(!OwBossFrost(&b) && !OwBossHolds(&b));
	}
	See(&b, 0, 430), OwBossStep(&b);
	while (OwBossFlags(&b, 0) & kBossSafe) See(&b, 0, 430), OwBossStep(&b);
	CHECK(OwBossFrost(&b));
	Start(&b, 1, 430);
	Run(&b, kBossStun);
	CHECK(OwBossFrost(&b));
	for (n = 0; b.state == kBossStun && n < 300; n++) See(&b, 0, 430), OwBossStep(&b);
	CHECK(n == 100);  // 70, and the 30 he missed.
	b.kind = kOwBossBowser, b.state = kBossWalk, b.frost = 0;
	CHECK(!OwBossFrost(&b));
	b.kind = kOwBossReznor;
	CHECK(!OwBossFrost(&b));
}

TEST_MAIN(Roof(); Push(); Leap(); Spots(); Hits(); Phases(); Charge(); Ends(); StockRoom(); Frosted())
