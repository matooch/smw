// Boss framework, the pure part (ticket 084). Integers only; every number is from BOSSES.md 1 and 2.
#include "ow_boss.h"
#include "ow_side.h"
#include <stdlib.h>
#include <string.h>

static const OwBossState kCaptainStates[kBossStates] = {
  [kBossWalk] = {"shield", {100}, kBossOpen},
  [kBossCrouch] = {"withdraw", {40}, kBossOpen},
  [kBossCharge] = {"rush", {0}, kBossHeavy},
  [kBossDizzy] = {"dizzy", {80}, kBossOpen},
  [kBossCall] = {"horn", {45}, kBossOpen},
  [kBossBeaten] = {"beaten", {90}, kBossSafe},
};

static const OwBossState kBrambleStates[kBossStates] = {
  [kBossCountdown] = {"countdown", {kBossCountdownFrames, kBossCountdownFrames, kBossCountdownFrames}, kBossSafe},
  [kBossWipe] = {"wipe", {kBossWipeFrames, kBossWipeFrames, kBossWipeFrames}, kBossSafe},
  [kBossIntro] = {"intro", {120, 120, 120}, kBossSafe},
  [kBossWalk] = {"walk", {120, 90, 90}, 0},
  [kBossCrouch] = {"crouch", {40, 32, 30}, 0},
  [kBossLeap] = {"leap", {48, 48, 40}, kBossHeavy},
  [kBossLand] = {"land", {12, 12, 8}, 0},
  [kBossStun] = {"stun", {70, 60, 48}, kBossOpen},
  [kBossTremble] = {"tremble", {60, 50, 50}, 0},
  [kBossCall] = {"call", {30, 30, 30}, 0},
  [kBossScrape] = {"scrape", {48, 48, 48}, 0},
  [kBossCharge] = {"charge", {200, 200, 200}, kBossHeavy},
  [kBossDizzy] = {"dizzy", {90, 90, 90}, kBossOpen},
  [kBossSplit] = {"split", {kBossSplitFrames + kBossHopFrames, kBossSplitFrames + kBossHopFrames, kBossSplitFrames + kBossHopFrames}, kBossSafe},
  [kBossBeaten] = {"beaten", {150, 150, 150}, kBossSafe},
};
// Only the framework's own states: between intro and beaten the original game's code is the fight.
static const OwBossState kRoomStates[kBossStates] = {
  [kBossCountdown] = {"countdown", {kBossCountdownFrames}, kBossSafe},
  [kBossWipe] = {"wipe", {kBossWipeFrames}, kBossSafe},
  [kBossIntro] = {"intro", {120}, kBossSafe},
  [kBossWalk] = {"fight", {0}, kBossOpen},
  [kBossBeaten] = {"beaten", {900}, kBossSafe},  // The room's own ending cuts this short (OwBossRoomOver).
};
static const OwBossState kRoofStates[kBossStates] = {  // After a wipe there is time to read what he says.
  [kBossCountdown] = {"countdown", {kBossCountdownFrames, kBossCountdownFrames, kBossCountdownFrames}, kBossSafe},
  [kBossWipe] = {"wipe", {180, 180, 180}, kBossSafe},
  [kBossIntro] = {"intro", {120}, kBossSafe},
  [kBossWalk] = {"fight", {0}, kBossOpen},
  [kBossBeaten] = {"beaten", {900}, kBossSafe},
};
static const uint8_t kBramblePatterns[3][4] = {
  {kBossCrouch, kBossTremble}, {kBossCrouch, kBossTremble, kBossScrape, kBossTremble}, {kBossCrouch},
};
const OwBossDef kOwBossDefs[kOwBossKinds] = {
  [kOwBossBramblebrow] = {"BRAMBLEBROW", 24, 5, 6, kBramblePatterns, kBrambleStates,
    "ME BIG. YOU SMALL.\nME DO THE MATH.", "YOUR HALF LOST IT!\nNO, YOUR HALF!"},
  [kOwBossIggy] = {"IGGY", 1, 6, 8, NULL, kRoomStates,
    "Stand on my floor.\nNotice anything? Hee hee!", "The floor was meant\nto tilt YOUR way!", 0x97, 2},
  [kOwBossMorton] = {"MORTON", 54, 7, 9, NULL, kRoomStates,
    "I have a long speech.\nFirst I will land on you.", "As I was saying,\now, and also, ow.", 0x9a},
  [kOwBossLemmy] = {"LEMMY", 80, 8, 10, NULL, kRoomStates,
    "Pick a Lemmy, any Lemmy!\nTwo of us are lying.", "You guessed!\nAgain! Again! No?", 0x93},
  [kOwBossLudwig] = {"LUDWIG", 88, 8, 11, NULL, kRoomStates,
    "In three movements:\nfire, spin and silence.", "The critics\nare always so rough.", 0x98},
  [kOwBossRoy] = {"ROY", 144, 9, 12, NULL, kRoomStates,
    "Room's too big for you.\nLet me fix that.", "Fine. You hit like\na wall. Respect.", 0x99},
  [kOwBossWendy] = {"WENDY", 156, 10, 13, NULL, kRoomStates,
    "Mind the floor, dear.\nIt just did its nails.", "I'm fine! I meant\nto do that! Hmph!", 0xd3},
  [kOwBossLarry] = {"LARRY", 1, 12, 14, NULL, kRoomStates,
    "Nobody crosses my bridge!\nI counted. Nobody. Ever.", "Okay. One.\nOne person crossed.", 0x96, 3},
  [kOwBossReznor] = {"REZNOR", 4, 10, 13, NULL, kRoomStates,
    "Four of us, one bridge.\nGuess what breaks first!", "The wheel! Not the wheel!\nWe just had it oiled!"},
  [kOwBossCaptain] = {"KOOPA CAPTAIN", 24, 6, 8, NULL, kCaptainStates, "Face my shield!", "Stand down!"},
  [kOwBossSwarm] = {"THE SWARM", 27, 7, 9, NULL, kSwarmStates, "Mind the gap!", "Back to the deep..."},
  [kOwBossCloudGuy] = {"CLOUD GUY", 40, 8, 10, NULL, kCloudGuyStates, "Nice weather you had.\nI fixed that.", "Fine. Have your sunshine.\nSee if I care."},
  [kOwBossBigBoo] = {"BIG BOO", 3, 8, 11, NULL, kRoomStates,
    "Don't look at me!\nI mean it! Eyes down!", "Everyone is staring...\nI'll be in the attic."},
  [kOwBossBowser] = {"BOWSER", 6, 12, 16, NULL, kRoofStates,
    "You dug all this way\nto lose? I'm touched.", "Fine! Keep your warm rock!\nIt gave me a headache!", 0x9b},
};

int OwBossHp(int base, int players) {  // BALANCE 4.4.
  return base * (100 + 60 * (players - 1)) / 100;
}

int OwBossThirds(const OwBoss *b) { return 3 - (3 * b->hp + b->hp_max - 1) / b->hp_max; }

int OwBossPush(const OwBoss *b, bool stomp) {
  static const uint8_t kFrames[2][4] = {{16, 13, 12, 11}, {24, 20, 18, 16}};
  int n = 0;
  for (int p = 0; p < kOwPlayers; p++) n += b->players >> p & 1;
  return kFrames[stomp][n > 4 ? 3 : n ? n - 1 : 0];
}

int OwBossLeapY(int t, bool half) {
  return -((half ? 60 : 72) * t - 3 * t * t / 2);
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int HalfWidth(const OwBoss *b) { return OwBossHalves(b) ? 16 : 24; }

// In phase 3 only the jumping half has the state; the other one just walks.
int OwBossFlags(const OwBoss *b, int body) {
  int flags = kOwBossDefs[b->kind].states[b->state].flags;
  return OwBossHalves(b) && body != (b->step & 1) ? flags & kBossSafe : flags;
}

void OwBossBox(const OwBoss *b, int body, int *x0, int *y0, int *x1, int *y1) {
  const OwBossBody *o = &b->body[body];
  int size = 2 * HalfWidth(b), h = size;
  if (b->kind == kOwBossCaptain) {
    *x0 = (o->x >> 4) - 14, *x1 = *x0 + 28;
    *y0 = b->state == kBossCrouch || b->state == kBossCharge ? -26 : -38;
    *y1 = 0;
    return;
  }
  if (b->kind == kOwBossCloudGuy) {
    *x0 = (o->x >> 4) - 20, *x1 = *x0 + 40, *y1 = (o->y >> 4) - 2, *y0 = *y1 - 54;
    return;
  }
  if (b->state == kBossCrouch && !(OwBossHalves(b) && body != (b->step & 1)))
    h = h * 2 / 3;
  *x0 = (o->x >> 4) - size / 2 + 4, *x1 = (o->x >> 4) + size / 2 - 4;
  *y0 = (o->y >> 4) - h + 8, *y1 = o->y >> 4;
}

int OwBossNextPlayer(unsigned alive, int after) {
  for (int i = 1; i <= kOwPlayers; i++)
    if (alive >> (after + i) % kOwPlayers & 1)
      return (after + i) % kOwPlayers;
  return after;
}

static void Enter(OwBoss *b, int state) {
  b->state = state;
  b->timer = 0;
  memset(b->open_hits, 0, sizeof(b->open_hits));
  if (kOwBossDefs[b->kind].states[state].flags & kBossOpen)  // The long wait of an awake hit must not cost an opening.
    for (int p = 0; p < kOwPlayers; p++) b->hit_wait[p] = Clamp(b->hit_wait[p], 0, kBossHitWait);
}

// The next attack comes from the phase's pattern. Phases change only here, between attacks.
static void NextAttack(OwBoss *b) {
  b->attacks++;
  b->target = OwBossNextPlayer(OwBossAlive(b), b->target);
  if (OwBossHalves(b)) {
    b->step ^= 1;
    Enter(b, kBossWalk);
    return;
  }
  int phase = b->hp * 3 <= b->hp_max ? 2 : b->hp * 3 <= b->hp_max * 2 ? 1 : 0;
  if (phase == 2) {
    b->phase = 2, b->step = 0;
    Enter(b, kBossSplit);
    return;
  }
  if (phase > b->phase)
    b->phase = phase, b->step = 0;
  else if (++b->step >= 4 || !kOwBossDefs[b->kind].patterns[b->phase][b->step])
    b->step = 0;
  Enter(b, kBossWalk);
}

static void Face(OwBoss *b, int body, int target) {
  int dx = b->px[target] - (b->body[body].x >> 4);
  if (abs(dx) > 8)
    b->body[body].dir = dx < 0 ? -1 : 1;
}

static void Walk(OwBoss *b, int body, int target, int speed) {
  OwBossBody *o = &b->body[body];
  int half = HalfWidth(b);
  Face(b, body, target);
  if (abs(b->px[target] - (o->x >> 4)) > 8)
    o->x = Clamp(o->x + o->dir * speed, half * 16, (OwBossWidth(b) - half) * 16);
}

static void Waves(OwBoss *b, int body) {
  int x = b->body[body].x >> 4, half = HalfWidth(b);
  for (int side = -1; side <= 1; side += 2)
    for (int i = 0; i < kOwBossShots; i++)
      if (!b->shot[i].life) {
        b->shot[i] = (OwBossShot){x + side * half, side * 2, OwBossHalves(b) ? 40 : 64, 0, 0};
        break;
      }
}

// Where Goombas will land: 64, 128, 192... px from the body on alternating sides, away from the players.
static void PickSpots(OwBoss *b) {
  static const int16_t kShift[] = {0, 40, -40, 80, -80, 120, -120};
  int alive = OwBossAlive(b), n = 0;
  for (int p = 0; p < kOwPlayers; p++)
    n += alive >> p & 1;
  n = b->phase + 2 + n / 2;
  if (n > kBossMaxMinions - b->minions)
    n = kBossMaxMinions - b->minions;
  b->spots = 0;
  for (int i = 0; i < n; i++) {
    int base = (b->body[0].x >> 4) + (i & 1 ? -1 : 1) * b->body[0].dir * 64 * (i + 1);
    for (unsigned s = 0; s < sizeof(kShift) / sizeof(kShift[0]); s++) {
      int x = Clamp(base + kShift[s], 16, OwBossWidth(b) - 16);
      bool ok = true;
      for (int p = 0; p < kOwPlayers; p++)
        ok &= !(alive >> p & 1) || abs(b->px[p] - x) >= 32;
      for (int j = 0; j < b->spots; j++)
        ok &= abs(b->spot[j] - x) >= 24;
      if (!ok) continue;
      b->spot[b->spots++] = x;
      break;
    }
  }
}

// He falls apart where both halves have room to hop 24 px outward.
static void SplitBody(OwBoss *b, int gap) {
  int w = OwBossWidth(b), x = Clamp(b->body[0].x >> 4, 40, w - 40);
  b->body[1] = b->body[0];
  b->body[0].x = (x - gap) * 16, b->body[1].x = (x + gap) * 16;
  b->body[0].dir = -1, b->body[1].dir = 1;
  b->body[1].alive = 1;
}

static void Finish(OwBoss *b) {
  if (kOwBossDefs[b->kind].level) {
    Enter(b, kBossBeaten);
    return;
  }
  if (!OwBossHalves(b)) SplitBody(b, 16);  // Beaten in one blow: he still falls apart.
  memset(b->shot, 0, sizeof(b->shot));
  b->spots = 0;
  Enter(b, kBossBeaten);
}

void OwBossBegin(OwBoss *b, int kind, int stronghold, const OwArena *arena) {
  memset(b, 0, sizeof(*b));
  b->arena = *arena;
  b->kind = kind, b->stronghold = stronghold;
  memset(b->away, 255, sizeof(b->away));
}

// The countdown is over. Everyone alive in the lantern room or the arena is in the fight.
static void StartFight(OwBoss *b) {
  int n = 0, left = (b->arena.lobby_x0 - b->arena.x0) * 16, right = (b->arena.lobby_x1 + 1 - b->arena.x0) * 16;
  if (left > 0) left = 0;
  if (right < OwBossWidth(b)) right = OwBossWidth(b);
  for (int p = 0; p < kOwPlayers; p++)
    if (b->away[p] < 2 && b->px[p] >= left && b->px[p] < right && b->py[p] <= 16 && b->py[p] > -b->arena.height * 16)
      b->players |= 1 << p, n++;
  if (!n) {
    b->kind = kOwBossNone;
    return;
  }
  b->hp = b->hp_max = b->kind == kOwBossBowser ? n > 2 ? 9 : 6 : OwBossHp(kOwBossDefs[b->kind].hp, n);  // Two or three throws a third.
  b->target = OwBossNextPlayer(b->players, kOwPlayers - 1);
  bool from_left = b->arena.gate_in < b->arena.x0;
  // Near enough to be on the screen of a player who has just come in.
  b->body[0] = (OwBossBody){OwBossWidth(b) * (from_left ? 6 : 10), -b->arena.height * 256, 0, from_left ? -1 : 1, 1};
  Enter(b, kBossIntro);
}

static void StepBeaten(OwBoss *b) {
  int exit = b->arena.gate_out > b->arena.x1 ? 1 : -1;
  int side = b->body[0].x <= b->body[1].x ? -16 : 16;
  if (b->timer < 60 && abs(b->body[0].x - b->body[1].x) < 32 * 16)  // Room to look at each other.
    b->body[0].x = Clamp(b->body[0].x + side, 256, OwBossWidth(b) * 16 - 256), b->body[1].x = Clamp(b->body[1].x - side, 256, OwBossWidth(b) * 16 - 256);
  for (int i = 0; i < 2; i++) {
    OwBossBody *o = &b->body[i];
    if (o->y < 0) o->y = o->y > -64 ? 0 : o->y + 64;
    if (b->timer == 60) o->dir = b->body[0].x < b->body[1].x ? (i ? -1 : 1) : (i ? 1 : -1);
    if (b->timer >= kBossExitFrame) {
      o->dir = exit;
      o->x += exit * 6 * 16;  // Gone well before the key lands.
    }
  }
}

static void StepRoom(OwBoss *b) {
  if (b->state == kBossIntro && !b->timer) {  // Wait for the room to load and fade in.
    int seen = 255;
    for (int p = 0; p < kOwPlayers; p++)
      if ((OwBossAlive(b) >> p & 1) && b->away[p] < seen) seen = b->away[p];
    if (seen > 1 && seen < 255) return;
  }
  b->timer++;
  if (b->state == kBossIntro && b->timer >= kRoomStates[kBossIntro].frames[0]) Enter(b, kBossWalk);
  else if (b->state == kBossWalk && b->timer == 120) b->attacks = 1;  // He has had his say.
  else if (b->state == kBossBeaten && b->timer >= (OwBossEnding(b) ? kEndLeaves : kRoomStates[kBossBeaten].frames[0])) b->kind = kOwBossNone;
}

// The two escorts use arena coordinates like the captain. A split zone never spawns a second pair.
static void CaptainStep(OwBoss *b) {
  OwBossBody *o = b->body;
  int width = OwBossWidth(b);
  bool done = ++b->timer >= kCaptainStates[b->state].frames[0];
  if (b->state == kBossBeaten) {
    if (done) b->kind = kOwBossNone;
    return;
  }
  if (!b->players) {
    if (++b->minions >= kBooEmpty) b->kind = kOwBossNone;
    return;
  }
  b->minions = 0;
  for (int i = 0; i < 2; i++) {
    OwBossShot *s = &b->shot[i];
    if (!s->life) continue;
    s->x += s->vx;
    if (s->x <= 24 || s->x >= width - 24) s->vx = -s->vx;
  }
  if (b->state == kBossWalk || b->state == kBossCharge) {
    int lo = 32 * 16, hi = (width - 32) * 16;
    o->x += o->dir * (b->state == kBossCharge ? 40 : 10);
    if (o->x <= lo || o->x >= hi) {
      o->x = Clamp(o->x, lo, hi);
      o->dir = -o->dir;
      if (b->state == kBossCharge) {
        b->events |= kBossEvThud;
        if (++b->step == 2) Enter(b, kBossDizzy);
      }
    }
    if (b->state == kBossWalk && done) Enter(b, kBossCrouch);
  } else if (done && b->state == kBossCrouch) {
    b->step = 0;
    Enter(b, kBossCharge);
  } else if (done && b->state == kBossDizzy && 2 * b->hp < b->hp_max) {
    Enter(b, kBossCall);
    b->events |= kBossEvGrowl;
  } else if (done) {
    if (b->state == kBossCall) {
      b->shot[0] = (OwBossShot){32, 1, 1, 0, 0};
      b->shot[1] = (OwBossShot){width - 32, -1, 1, 0, 0};
    }
    b->attacks++;
    Enter(b, kBossWalk);
  }
}

void OwBossStep(OwBoss *b) {
  const OwBossDef *def = &kOwBossDefs[b->kind];
  b->events = 0;
  if (!b->kind) return;
  if (b->bomb_wait) b->bomb_wait--;
  if (b->frost) b->frost--;
  if (b->flash) b->flash--;
  for (int p = 0; p < kOwPlayers; p++) {
    if (b->away[p] < 255) b->away[p]++;
    if (b->hit_wait[p]) b->hit_wait[p]--;
    if (b->calm[p]) b->calm[p]--;
  }
  if (b->kind == kOwBossCaptain) {
    CaptainStep(b);
    return;
  }
  if (b->kind == kOwBossSwarm) {
    OwSwarmStep(b);
    return;
  }
  if (b->kind == kOwBossCloudGuy) {
    OwCloudGuyStep(b);
    return;
  }
  for (int i = 0; i < kOwBossShots && !def->level; i++) {
    OwBossShot *s = &b->shot[i];
    if (s->life) s->x += s->vx, s->life--;
    if (s->x < 0 || s->x > OwBossWidth(b)) s->life = 0;
  }
  if (OwBossFighting(b) && b->state != kBossBeaten) {
    if (b->state != kBossIntro || b->timer >= kBossFreezeFrames)
      for (int p = 0; p < kOwPlayers; p++)
        if ((OwBossAlive(b) >> p & 1) && (b->away[p] >= kBossGoneFrames || (!def->level && (b->px[p] < -16 || b->px[p] > OwBossWidth(b) + 16))))
          b->players &= ~(1 << p);  // Left or disconnected.
    if (!OwBossAlive(b)) {
      memset(b->shot, 0, sizeof(b->shot));
      b->spots = 0;
      Enter(b, kBossWipe);
    } else if (!(OwBossAlive(b) >> b->target & 1)) {
      b->target = OwBossNextPlayer(OwBossAlive(b), b->target);
    }
  }
  if (OwBossHolds(b)) return;
  if (def->level && b->state >= kBossIntro) {
    StepRoom(b);
    return;
  }
  int t = ++b->timer, frames = def->states[b->state].frames[b->phase];
  int active = OwBossHalves(b) ? b->step & 1 : 0;
  OwBossBody *o = &b->body[active];
  bool half = OwBossHalves(b), done = t >= frames;
  static const uint8_t kSpeed[3] = {8, 12, 16};
  if (half && b->state >= kBossWalk && b->state <= kBossStun) {
    OwBossBody *idle = &b->body[!active];
    int next = OwBossNextPlayer(OwBossAlive(b), b->target);
    int gap = (o->x - idle->x) >> 4, way = b->px[next] - (idle->x >> 4);
    if (abs(gap) >= 40 || (gap < 0) != (way < 0))  // He doesn't walk into his other half: two warnings must not overlap.
      Walk(b, !active, next, 8);
  }

  switch (b->state) {
  case kBossCountdown:
    if (done) StartFight(b);
    return;
  case kBossWipe:
    if (done) b->kind = kOwBossNone;
    return;
  case kBossIntro:
    o->y = t >= kBossDropFrames ? 0 : -b->arena.height * 256 * (kBossDropFrames * kBossDropFrames - t * t) / (kBossDropFrames * kBossDropFrames);
    if (t == kBossDropFrames) b->events |= kBossEvShake | kBossEvThud;
    if (done) Enter(b, kBossWalk);
    break;
  case kBossWalk:
    Walk(b, active, b->target, half ? 8 : kSpeed[b->phase]);
    if (done) {
      Enter(b, def->patterns[b->phase][half ? 0 : b->step]);
      if (b->state == kBossTremble) PickSpots(b);
      if (b->state == kBossScrape) Face(b, 0, b->target);
      b->events |= kBossEvGrowl;
    }
    break;
  case kBossCrouch:
    Face(b, active, b->target);
    if (done) {
      int len = def->states[kBossLeap].frames[b->phase], w = HalfWidth(b);
      int to = Clamp(b->px[b->target], w, OwBossWidth(b) - w);
      o->vx = Clamp((to * 16 - o->x) / len, -40, 40);
      Enter(b, kBossLeap);
    }
    break;
  case kBossLeap:
    o->x += o->vx;
    o->y = done ? 0 : OwBossLeapY(t, half);
    if (done) {
      Enter(b, kBossLand);
      b->events |= kBossEvShake | kBossEvThud;
    }
    break;
  case kBossLand:
    if (t == 1) Waves(b, active);
    if (done) Enter(b, kBossStun);
    break;
  case kBossTremble:
    if (t % 12 == 0) b->events |= kBossEvScrape;
    if (done) Enter(b, kBossCall);
    break;
  case kBossScrape:
    if (t % 16 == 4) b->events |= kBossEvScrape;
    if (done) Enter(b, kBossCharge);
    break;
  case kBossCharge: {
    int w = HalfWidth(b) * 16, end = OwBossWidth(b) * 16 - w;
    o->x = Clamp(o->x + o->dir * 36, w, end);
    if (o->x == w || o->x == end || done) {
      Enter(b, kBossDizzy);
      b->events |= kBossEvShake | kBossEvThud;
    }
    break;
  }
  case kBossSplit:
    if (t == kBossSplitFrames) {
      SplitBody(b, 0);
      b->events |= kBossEvThud;
    } else if (t > kBossSplitFrames) {
      int n = t - kBossSplitFrames, w = OwBossWidth(b);
      for (int i = 0; i < 2; i++) {
        b->body[i].x = Clamp(b->body[i].x + (i ? 16 : -16), 256, (w - 16) * 16);
        b->body[i].y = -(n * (kBossHopFrames - n) * 16) / 10;
      }
    }
    if (done) Enter(b, kBossWalk);
    break;
  case kBossStun:
  case kBossDizzy: {
    int need = half ? 1 : 2;
    bool all = true;
    for (int p = 0; p < kOwPlayers; p++)
      all &= !(OwBossAlive(b) >> p & 1) || b->open_hits[p] >= need;
    if (all || done) NextAttack(b);
    break;
  }
  case kBossCall:
    if (done) NextAttack(b);
    break;
  case kBossBeaten:
    StepBeaten(b);
    if (done) b->kind = kOwBossNone;
    break;
  }
}

bool OwBossFrost(OwBoss *b) {
  if (b->frost || !OwBossFighting(b) || kOwBossDefs[b->kind].states[b->state].flags & kBossSafe || b->kind == kOwBossBowser || OwBossOpenRoom(b))
    return false;
  b->frost = kBossFrostWait;
  return true;
}

int OwBossHit(OwBoss *b, int player, int body, int damage, bool bomb) {
  if (!OwBossFighting(b) || !(OwBossAlive(b) >> player & 1) || !b->body[body].alive || b->hit_wait[player] ||
      (bomb && b->bomb_wait) || damage <= 0)
    return 0;
  int flags = OwBossFlags(b, body);
  if (flags & kBossSafe) return 0;
  bool open = flags & kBossOpen;
  if (!open && (damage /= 2) < 1) damage = 1;
  if (damage > b->hp) damage = b->hp;
  b->hp -= damage;
  // Not in the design: with only the 20-frame wait, a player who keeps bouncing on his thorns wins in 8 seconds,
  // openings or not. This makes it slower than fighting him as he is meant to be fought.
  b->hit_wait[player] = open ? kBossHitWait : kBossAwakeWait;
  if (open) b->open_hits[player]++;
  if (bomb) b->bomb_wait = kBossBombWait;
  b->flash = 8;
  if (!b->hp && OwBossSide(b)) Enter(b, kBossBeaten);
  else if (!b->hp) Finish(b);
  return damage;
}
