// Strongholds (ticket 082): where they stand, that the world around them stays whole, and the parts' state.
#include "test.h"
#include "ow_fort.h"
#include "ow_village.h"
#include "ow_world.h"
#include <string.h>

static uint64_t seed;
static int Tile(int x, int y) { return OwGenTile(seed, x, y); }

static void Place(void) {
  const OwFortSite *s = OwFortSiteAt(seed, 0);
  const OwFortDef *d = OwFortDefAt(0);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 1 && d->w == 60 && d->h == 30 && d->rooms == 9);
  CHECK((distance >= 150 && distance <= 350) || (distance <= -150 && distance >= -350));
  CHECK(s->top == 165 && s->y == 180);
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(0, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 1 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdRootHollow);
      int t = Tile(s->x + x, s->y + y);
      CHECK((t == kMatCastleStone) == OwFortCell(&fresh, 0, x, y));  // A fresh room needs no edits.
      CHECK(t == kMatCastleStone || t == kMatAir || (x < 0 && t == kMatLedge));
    }
  CHECK(!OwFortAt(seed, s->x + d->w, s->y, &sx, &sy) && !OwFortAt(seed, s->x - kFortApron - 1, s->y + 8, &sx, &sy));
  // The way down: from the open ground through a doorway, and never more than 3 rows between ledges.
  for (int side = -1; side <= 1; side += 2)
    for (int x = 3; x <= 6; x++)
      for (int up = 1; up <= 3; up++) CHECK(OwPassable(Tile(s->stump + side * x, s->ground - up)));
  int last = s->ground;
  for (int y = s->ground; y <= s->y + d->entry + 1; y++) {
    int ledges = 0;
    for (int x = s->stump - 2; x <= s->stump + 2; x++) ledges += Tile(x, y) == kMatLedge || Tile(x, y) == kMatCastleStone;
    for (int x = s->stump - 2; x <= s->stump + 2 && y <= s->y + d->entry; x++) CHECK(OwPassable(Tile(x, y)));
    if (!ledges) continue;
    CHECK(ledges == (y == s->y + d->entry + 1 ? 5 : 3) && y - last <= 3);
    last = y;
  }
  CHECK(last == s->y + d->entry + 1);
  for (int x = s->stump - 12; x <= s->stump + 12; x++) CHECK(!OwVillageAt(seed, x).count);
  // Bare dirt must be grass and covered dirt dirt, or the level table would read them as edits.
  for (int y = s->ground + 1; y < s->top + 62; y++)
    for (int x = s->left - 2; x < s->left + 82; x++) {
      int t = Tile(x, y);
      if (y > s->ground + 20 && (t == kMatDirt || t == kMatGrass)) CHECK((t == kMatGrass) == OwPassable(Tile(x, y - 1)));
    }
}

// Stronghold 2 has no stump: it lies in a grotto of its own, clear of the first.
static void Spore(void) {
  const OwFortSite *a = OwFortSiteAt(seed, 0), *s = OwFortSiteAt(seed, 1);
  const OwFortDef *d = OwFortDefAt(1);
  int distance = s->left + 40 - 16, sx, sy, depth;
  CHECK(d->number == 2 && d->w == 60 && d->h == 30 && d->rooms == 8);
  CHECK((distance >= 300 && distance <= 600) || (distance <= -300 && distance >= -600));
  CHECK(s->top == 215 && (s->left >= a->left + 80 || a->left >= s->left + 80 || s->top >= a->top + 60));
  OwForts fresh = {0};
  for (int y = 0; y < d->h; y++)
    for (int x = -kFortApron; x < d->w; x++) {
      if (OwFortRoomAt(1, x, y) < 0) continue;
      CHECK(OwFortAt(seed, s->x + x, s->y + y, &sx, &sy) == 2 && sx == x && sy == y);
      if (x >= 0) CHECK(OwDeepBiomeAt(seed, s->x + x, s->y + y, &depth) == kBiomeIdMushroomGrotto);
      int t = Tile(s->x + x, s->y + y);
      if (x < 0 || d->map[y][x] != '?') CHECK((t == kMatCastleStone) == OwFortCell(&fresh, 1, x, y));
      CHECK(t == kMatCastleStone || t == kMatAir || t == kMatCoin || t == kMatCoinBlock);
    }
  for (int y = s->ground - 20; y < s->y; y++) CHECK(!OwFortShaft(seed, s->stump, y));
}

static int g_dug_x, g_dug_y;
static int Dug(int x0, int y0, int x1, int y1) { return g_dug_x >= x0 && g_dug_x <= x1 && g_dug_y >= y0 && g_dug_y <= y1; }
static int Everywhere(int x0, int y0, int x1, int y1) { return (void)y0, (void)y1, 100000 - (x0 + x1) / 2; }

// An old world: the new stronghold goes where nobody has dug, and stays there.
static void Old(void) {
  uint16_t place[kFortMax] = {0};
  OwFortSite first = *OwFortSiteAt(seed, 1);
  g_dug_x = first.x + 30, g_dug_y = first.y + 15;
  place[0] = OwFortChoose(seed, 0, Dug);
  CHECK(place[0] == OwFortChoose(seed, 0, NULL));
  int n = OwFortChoose(seed, 1, NULL);
  place[1] = OwFortChoose(seed, 1, Dug);
  CHECK(place[1] > n && OwFortSetPlaces(place) && !OwFortSetPlaces(place));
  OwWorldForget();
  CHECK(!OwFortAt(seed, g_dug_x, g_dug_y, &(int){0}, &(int){0}));
  Place(), Spore();
  place[1] = OwFortChoose(seed, 1, Everywhere);  // Nowhere is free: the least.
  CHECK(place[1] >= 1 && place[1] <= kFortPlaces);
  OwFortSetPlaces((uint16_t[kFortMax]){0}), OwWorldForget();
}

static const OwFortPart *Part(int f, int room, int kind) {
  const OwFortRoom *r = &OwFortDefAt(f)->room[room - 1];
  for (int i = 0; i < r->count; i++)
    if (OwFortDefAt(f)->parts[r->first + i].kind == kind) return &OwFortDefAt(f)->parts[r->first + i];
  return NULL;
}

// What the game does when the tiles have caught up.
static void Settled(OwForts *s) { for (int i = 0; i < kFortUses; i++) s->use[i].dirty = 0; }
static void Stand(OwForts *s, int p, int room) { s->man[p] = (OwFortMan){1, room, 1, 0, 0, 0}; }

static void Rooms(void) {
  OwForts s = {0};
  int push;
  Stand(&s, 0, 0);
  CHECK(OwFortTick(&s, 1) == 1 && !s.use[0].fort);  // On the apron.
  Stand(&s, 0, 1);
  OwFortTick(&s, 1);
  const OwFortUse *u = OwFortUseOf(&s, 0, 1);
  const OwFortPart *sw = Part(0, 1, kFortSwitch), *door = Part(0, 1, kFortDoor);
  CHECK(u && u->fresh && u->enemies == 1 && u->clock == 1);
  CHECK(OwFortPartAt(&s, 0, 14, 7, &push) == door && OwFortPartAt(&s, 0, 14, 8, &push) == door && !OwFortPartAt(&s, 0, 14, 6, &push));
  CHECK(OwFortCell(&s, 0, 14, 8) && OwFortToggle(&s, 0, 1, sw) && !OwFortCell(&s, 0, 14, 7) && !OwFortCell(&s, 0, 14, 8));
  // Gone for less than a second: nothing happens. Longer: the room starts over.
  s.man[0].alive = 0;
  for (int i = 0; i < kFortEmptyFrames - 1; i++) OwFortTick(&s, 1);
  CHECK(!u->closing && !OwFortCell(&s, 0, 14, 8));
  Stand(&s, 0, 1);
  OwFortTick(&s, 1);
  CHECK(!u->empty);
  Stand(&s, 0, 0);
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(u->closing && OwFortCell(&s, 0, 14, 8));
  Settled(&s);
  OwFortTick(&s, 1);
  CHECK(!OwFortUseOf(&s, 0, 1));
  // Into room 2: room 1 is done, its door open and its switch dead, for a late player too.
  Stand(&s, 0, 1), OwFortTick(&s, 2);
  OwFortToggle(&s, 0, 1, sw);
  Stand(&s, 0, 2), Stand(&s, 1, 1), OwFortTick(&s, 2);
  CHECK(s.save[0].finished == 1 && !OwFortCell(&s, 0, 14, 8) && !OwFortToggle(&s, 0, 1, sw));
  Settled(&s), OwFortTick(&s, 2);
  CHECK(!OwFortUseOf(&s, 0, 1) && !OwFortCell(&s, 0, 14, 8));
  // Bridges: off, on, off, and there for good when the room is done.
  const OwFortPart *step = Part(0, 2, kFortBlock);
  CHECK(!OwFortCell(&s, 0, step->x, step->y));
  OwFortToggle(&s, 0, 2, Part(0, 2, kFortSwitch));
  CHECK(OwFortCell(&s, 0, step->x, step->y));
  OwFortToggle(&s, 0, 2, Part(0, 2, kFortSwitch));
  CHECK(!OwFortCell(&s, 0, step->x, step->y));
  Stand(&s, 0, 3), OwFortTick(&s, 2);
  CHECK(OwFortCell(&s, 0, step->x, step->y));
  // Push blocks: the lower one first; the upper falls into its place; both end where the file says.
  CHECK(OwFortCell(&s, 0, 48, 5) && OwFortCell(&s, 0, 48, 6));
  CHECK(!OwFortMove(&s, 0, 3, 1, 1, 0, true) && !OwFortMove(&s, 0, 3, 0, 0, 1, false));
  CHECK(OwFortMove(&s, 0, 3, 1, 1, 0, false) && OwFortMove(&s, 0, 3, 1, 0, 1, false) && OwFortMove(&s, 0, 3, 1, 0, 1, false));
  CHECK(!OwFortMove(&s, 0, 3, 1, 0, 1, false) && OwFortCell(&s, 0, 49, 8));
  CHECK(OwFortMove(&s, 0, 3, 0, 0, 1, false) && OwFortMove(&s, 0, 3, 0, 1, 0, false) && OwFortMove(&s, 0, 3, 0, 0, 1, false));
  CHECK(OwFortCell(&s, 0, 49, 7) && !OwFortCell(&s, 0, 48, 5) && !OwFortCell(&s, 0, 48, 6));
  Stand(&s, 0, 4), Stand(&s, 1, 4), OwFortTick(&s, 2);
  CHECK(OwFortCell(&s, 0, 49, 7) && OwFortCell(&s, 0, 49, 8) && s.save[0].finished == 7);
  // One switch, two effects.
  const OwFortPart *wall = Part(0, 4, kFortBlock);
  door = Part(0, 4, kFortDoor);
  CHECK(!OwFortCell(&s, 0, wall->x, wall->y) && OwFortCell(&s, 0, door->x, door->y));
  OwFortToggle(&s, 0, 4, Part(0, 4, kFortSwitch));
  CHECK(OwFortCell(&s, 0, wall->x, wall->y) && !OwFortCell(&s, 0, door->x, door->y));
  // A timer turns its channel off, so the next hit is an "on" again.
  Stand(&s, 0, 5), OwFortTick(&s, 2);
  CHECK(!OwFortCell(&s, 0, wall->x, wall->y));
  const OwFortPart *timed = Part(0, 5, kFortTimed);
  sw = Part(0, 5, kFortSwitch);
  OwFortToggle(&s, 0, 5, sw);
  for (int i = 1; i < 480; i++) OwFortTick(&s, 2);
  CHECK(OwFortOn(&s, 0, 5, 0) && OwFortCell(&s, 0, timed->x, timed->y));
  OwFortTick(&s, 2);
  CHECK(!OwFortOn(&s, 0, 5, 0) && !OwFortCell(&s, 0, timed->x, timed->y));
  OwFortToggle(&s, 0, 5, sw);
  CHECK(OwFortCell(&s, 0, timed->x, timed->y));
  // The key: one at a time, lost with its holder, spent on the lock, which stays open when the room resets.
  Stand(&s, 0, 6), Stand(&s, 1, 6), OwFortTick(&s, 2);
  const OwFortPart *lock = Part(0, 6, kFortLock);
  CHECK(OwFortKeyThere(&s, 0, 6) && !OwFortUnlock(&s, 0, 6, lock, 0));
  s.key[1] = 1;
  OwFortTick(&s, 2);
  CHECK(!OwFortKeyThere(&s, 0, 6) && !OwFortUnlock(&s, 0, 6, lock, 0));
  OwFortTick(&s, 1);  // Player 2 left the game.
  CHECK(!s.key[1] && OwFortKeyThere(&s, 0, 6));
  s.key[0] = 1, Stand(&s, 0, 0), OwFortTick(&s, 1);
  CHECK(!s.key[0]);  // Carried out onto the apron.
  s.key[0] = 1, Stand(&s, 0, 6), OwFortTick(&s, 1);
  CHECK(OwFortUnlock(&s, 0, 6, lock, 0) && !s.key[0] && !OwFortKeyThere(&s, 0, 6) && !OwFortCell(&s, 0, lock->x, lock->y));

  // Saved and loaded, halfway through a room.
  OwFortToggle(&s, 0, 6, Part(0, 6, kFortSwitch));
  s.save[0].checkpoint = 7, s.save[0].chests[2] = 2;
  uint8_t a[kFortSaveBytes], b[kFortSaveBytes];
  static OwForts t;
  OwFortPut(&s, a);
  CHECK(OwFortGet(&t, a));
  OwFortPut(&t, b);
  CHECK(!memcmp(a, b, sizeof(a)) && t.save[0].finished == 31 && t.save[0].locks == 1 && OwFortOn(&t, 0, 6, 0));
  a[1] = 4;  // Room 11 of 9.
  CHECK(!OwFortGet(&t, a));

  // Four players leaving four rooms for four others never run out of entries for long.
  s = (OwForts){0};
  for (int p = 0; p < 4; p++) Stand(&s, p, 1 + p);
  for (int i = 0; i < 3; i++) OwFortTick(&s, 4), Settled(&s);
  for (int p = 0; p < 4; p++) Stand(&s, p, 5 + p);
  for (int i = 0; i < 3; i++) OwFortTick(&s, 4), Settled(&s);
  for (int p = 0; p < 4; p++) CHECK(OwFortUseOf(&s, 0, 5 + p) || OwFortDone(&s, 0, 5 + p));
  CHECK(!OwFortDone(&s, 0, 8));
  // The boss's room: open towards the lantern, shut towards the vault until he is beaten.
  const OwFortPart *in = Part(0, 7, kFortGate), *out = Part(0, 8, kFortGate);
  CHECK(OwFortBossRoom(0, 8) && !OwFortBossRoom(0, 7) && !OwFortCell(&s, 0, in->x, in->y));
  CHECK(OwFortCell(&s, 0, out->x, out->y) && OwFortCell(&s, 0, out->x, out->y - 1));
  CHECK(OwFortBossBeaten(&s, 0) && !OwFortBossBeaten(&s, 0) && OwFortDone(&s, 0, 8) && !OwFortCell(&s, 0, out->x, out->y));
}

static void Caps(void) {
  OwForts s = {0};
  int push;
  s.man[0] = (OwFortMan){2, 3, 1, 0, 0, 0};
  OwFortTick(&s, 1);
  const OwFortPart *cap = Part(1, 3, kFortCap), *sw = Part(1, 3, kFortSwitch);
  CHECK(!cap->a && cap->b && OwFortCell(&s, 1, cap->x, cap->y) && !OwFortBounces(&s, 1, cap->x, cap->y));
  OwFortToggle(&s, 1, 3, sw);
  CHECK(OwFortBounces(&s, 1, cap->x, cap->y) && OwFortBounces(&s, 1, cap->x + 1, cap->y) && !OwFortBounces(&s, 1, cap->x + 2, cap->y));
  OwFortToggle(&s, 1, 3, sw);
  CHECK(!OwFortBounces(&s, 1, cap->x, cap->y));
  // Alone in room 3 with the switch on, then gone: the cap sleeps again.
  OwFortToggle(&s, 1, 3, sw);
  s.man[0] = (OwFortMan){2, 0, 1, 0, 0, 0};
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(!OwFortBounces(&s, 1, cap->x, cap->y));
  Settled(&s), OwFortTick(&s, 1);
  // The cork: the cap sleeps until it is off both halves, and again when the room starts over.
  s.man[0] = (OwFortMan){2, 5, 1, 0, 0, 0};
  OwFortTick(&s, 1);
  const OwFortPart *cork = Part(1, 5, kFortPush);
  CHECK(OwFortPartAt(&s, 1, cork->x, cork->y + 1, &push)->kind == kFortCap);
  CHECK(!OwFortBounces(&s, 1, cork->x, cork->y + 1) && !OwFortBounces(&s, 1, cork->x - 1, cork->y + 1));
  CHECK(OwFortMove(&s, 1, 5, 0, -1, 0, false) && !OwFortBounces(&s, 1, cork->x, cork->y + 1));
  CHECK(OwFortMove(&s, 1, 5, 0, -1, 0, false) && OwFortBounces(&s, 1, cork->x, cork->y + 1));
  s.man[0].room = 0;
  for (int i = 0; i < kFortEmptyFrames; i++) OwFortTick(&s, 1);
  CHECK(!OwFortBounces(&s, 1, cork->x, cork->y + 1));
  // The gate to a boss in an arena stays shut until he is beaten; then the vault is open too.
  const OwFortPart *gate = Part(1, 7, kFortGate);
  CHECK(OwFortCell(&s, 1, gate->x, gate->y) && OwFortCell(&s, 1, gate->x, gate->y - 1));
  CHECK(OwFortArenaGate(1, 7) && !OwFortArenaGate(1, 8) && !OwFortArenaGate(0, 7) && !OwFortArenaGate(0, 8));
  CHECK(OwFortBossBeaten(&s, 1) && !OwFortBossBeaten(&s, 1) && OwFortDone(&s, 1, 7) && !OwFortCell(&s, 1, gate->x, gate->y));
  CHECK(Part(1, 8, kFortChest)->a == kFortChestReward && Part(1, 8, kFortPipe));
  CHECK(OwFortStalk(1, 5, 28) == 0 && OwFortStalk(1, 28, 28) == 1 && OwFortStalk(1, 29, 27) == 2 && !OwFortStalk(1, 30, 27));
}

int main(void) {
  for (seed = 1; seed <= 200; seed++) Place(), Spore(), Old();
  seed = 1234;
  Place(), Spore();
  Rooms();
  Caps();
  if (g_fail) { printf("%d failed\n", g_fail); return 1; }
  puts("ok");
  return 0;
}
