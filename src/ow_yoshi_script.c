// SMW_OW_SCRIPT=170 to 179: Yoshi plays (ticket 171a). Each is a list of steps, one per player with | between them; SMW_OW_RIDE
// gives another list. A step is a letter and a number:
//   g walk to that column from the start   a walk up to the Yoshi with that id (0: his own away or grown one)   s hotbar slot
//   p place button   t tongue   w wait n*10 frames   r, l hold that way n*10 frames   R, L the same with jumps   u jump n*10 frames
//   d hop off   m jump onto his own Yoshi (n: for n*10 frames at most)   f feed it   F fill every sprite slot (offline)   x until the Yoshi with that id is grown   k be killed by a debug hit
//   i walk up to the innkeeper
//   z until both players are in one zone (0) or in two (1)   c until that clock day
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_yoshi_game.h"
#include "ow_mode.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kJump = 1, kRun = 2, kDown = 0x20, kLeft = 0x40, kRight = 0x80, kSpin = 0x100 };

static const char *const kPlays[10] = {
  [0] = "w20 g1 s1 p1 w10 p1 s2 x5 w20",  // An egg in the nest, a baby, three meals. Needs SMW_OW_CLOCK_JUMP.
  [1] = "w20 m0 r20 t1 R40 u4 w5 l20 d0 w10 m0 l30 d0 w20",  // Ride, tongue, jumps, off, on again, home.
  [2] = "w20 m20 w5 s2 f0 m0 r10 d0 w20",  // SMW_OW_RAISE=2: a hungry one refuses until it is fed.
  [3] = "w20 m0 r90 w60",  // SMW_OW_RAISE=4: into the lava. With SMW_OW_SPAWN=4,x,y: into a Koopa.
  [4] = "w5 p1 m0 w50 p1 w5 p1 w5 u1 w30 r20 d0 w20",  // Star wells: woken, then twice there and back on a Yoshi.
  // Two players, online: each rides off, gets off and on again alone, and they meet again.
  [5] = "w20 m0 L40 t1 z1 d0 w10 m0 g0 z0 w20 t1 d0 w10 m0 w40 | w20 m0 R60 t1 z1 d0 w10 m0 g4 z0 w20 t1 d0 w10 m0 w40",
  // Among enemies, and with SMW_OW_RAISE=6 through a pond: tongues, hits, falls, apart and together. A deadlier 175.
  [6] = "w20 m0 t1 R30 t1 t1 L60 t1 z1 R20 t1 u2 L20 g0 m300 g0 z0 t1 d0 m300 t1 R40 L40 m300 w10 | w20 m0 t1 R40 t1 t1 R40 t1 z1 L20 t1 u2 R30 t1 m300 g3 z0 t1 d0 m300 t1 R40 L40 m300 w10",
  [7] = "w10 i0 p1 w8 p1 w8 p1 w8",  // SMW_OW_FINDVILLAGE=1: what the innkeeper says about the first egg.
  [8] = "w10 p1 w20",  // Beside the chest with that egg.
  // From the egg to a ride on it, then as 175. Needs what 170 needs.
  [9] = "w20 g1 s1 p1 w10 p1 s2 x5 w20 m0 t1 u2 L30 t1 z1 d0 w10 m0 g0 z0 w20 d0 w5 m0 w20 | w20 m0 R50 t1 z1 d0 w130 s2 f0 m0 g4 z0 w20 d0 w5 m0 w20",
};

static int Slot(void) {
  for (int p = 0; p < OwZoneSlots(); p++)
    if (OwZonePlayer(p) == OwZoneLocalPlayer()) return p;
  return 0;
}

static uint8_t Ctx(int p, const void *var) { return *SmwPlayerCtxByte(p, var); }

// Walks to world pixel x and stops there. True when he stands.
static bool Walk(int p, int x, uint32_t *pad) {
  int dx = x - (g_ow.window_x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8), speed = (int8)Ctx(p, &player_xspeed);
  int stop = speed * abs(speed) / 512;  // Where he slides to.
  if (abs(dx) <= 3 && !speed) return true;
  if (abs(dx - stop) > 2) *pad |= dx - stop > 0 ? kRight : kLeft;
  if (abs(dx) > 24 && abs(speed) < 6 && snes_frame_counter % 48 < 24) *pad |= kJump;  // Up a step.
  return false;
}

void OwYoshiScript(int script, uint32_t *pad) {
  static const char *at;
  static unsigned t, tick;
  static int32_t start;
  static char op;
  static int n, pet;  // Pet: the one he raised with x.
  int p = Slot(), me = OwZoneLocalPlayer();
  *pad = 0;
  if (misc_game_mode != 20) return;
  if (!tick++) {
    at = getenv("SMW_OW_RIDE") ? getenv("SMW_OW_RIDE") : kPlays[script - 170];
    if (me && at && strchr(at, '|')) at = strchr(at, '|') + 1;
    start = g_ow.spawn_x;
  }
  int used;
  if (!op) {
    while (at && (*at == ',' || *at == ' ')) at++;
    if (!at || sscanf(at, " %c%d%n", &op, &n, &used) != 2 || op == '|') {
      op = 0;
      return;
    }
    at += used, t = 0;
  }
  OwYoshi *mine = NULL;
  for (int i = 0; i < kYoshiMax && !mine; i++)
    if (g_ow.yoshis.rec[i].stage == kYoshiGrown && g_ow.yoshis.rec[i].owner == me) mine = &g_ow.yoshis.rec[i];
  if (OwYoshiAway(&g_ow.yoshis, me)) mine = OwYoshiAway(&g_ow.yoshis, me);
  else if (pet) mine = OwYoshiFind(&g_ow.yoshis, pet);
  OwYoshi *that = strchr("ax", op) && n ? OwYoshiFind(&g_ow.yoshis, n) : mine;
  bool riding = Ctx(p, &player_riding_yoshi_flag) != 0, air = Ctx(p, &player_in_air_flag) != 0, done = false;
  t++;
  int x = g_ow.window_x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8;
  switch (op) {
  case 'g': done = Walk(p, (start + n) * 16 + 8, pad); break;
  case 'a': done = !that || Walk(p, that->x + (that->x < x ? 14 : -14), pad); break;
  case 's': *pad = n * kPadSlot, done = t > 1; break;
  case 'p': *pad = t < 4 ? kPadPlace : 0, done = t > 20; break;
  case 't': *pad = t < 4 ? kPadPower : 0, done = t > 40; break;
  case 'w': done = t >= n * 10u; break;
  case 'b': *pad = kRight | kRun, done = t >= n * 10u; break;  // Sprint right.
  case 'r': case 'l': *pad = op == 'r' ? kRight : kLeft, done = t >= n * 10u; break;
  case 'R': case 'L': *pad = (op == 'R' ? kRight : kLeft) | (t % 40 < 24 ? kJump : 0), done = t >= n * 10u; break;
  case 'u': *pad = kJump, done = t >= n * 10u; break;
  case 'd': *pad = t % 30 == 5 ? kSpin | kJump : 0, done = !riding && !air && t > 5; break;
  case 'f':
    done = !that || !OwYoshiWantsFood(that, g_ow.clock);
    if (!done && Walk(p, that->x + (that->x < x ? 14 : -14), pad)) *pad = t % 40 < 4 ? kPadPlace : 0;
    break;
  case 'F':
    for (int k = 0; k < 12; k++)
      if (!spr_current_status[k]) {
        spr_current_status[k] = 8, spr_spriteid[k] = 0x21;
        SetSprXPos(k, (int16)player_xpos + k * 8 + 130);
        SetSprYPos(k, (int16)player_ypos - 40);
        InitializeNormalSpriteRAMTables(k);
      }
    done = true;
    break;
  case 'm':  // Beside it, a jump over it, down onto its back.
    if (riding) done = !air;
    else if (n && t >= n * 10u) done = true;
    else if (that && !air && t % 200 < 160) {
      if (abs(that->x - x) > 26 || abs(that->x - x) < 16) Walk(p, that->x + (that->x < x ? 20 : -20), pad);
      else *pad = kJump | (that->x > x ? kRight : kLeft);
    } else if (that) *pad = kJump | (abs(that->x - x) < 4 ? 0 : that->x > x ? kRight : kLeft);
    break;
  case 'x':  // Follows it with food in hand, a meal whenever it wants one.
    pet = n;
    done = that && that->stage == kYoshiGrown && t > 60;
    if (that && !done && that->stage == kYoshiBaby && OwYoshiWantsFood(that, g_ow.clock) && Walk(p, that->x + (that->x < x ? 14 : -14), pad))
      *pad = t % 40 < 4 ? kPadPlace : 0;
    break;
  case 'k': *pad = 0, done = t > 10; break;
  case 'i':
    done = !g_ow.town.count;
    for (int k = 0; k < g_ow.town.count; k++)
      if (g_ow.town.actors[k].role == kNpcInnkeeper) done = Walk(p, g_ow.town.left * 16 + g_ow.town.actors[k].x + 8, pad);
    break;
  case 'z': done = (OwZoneSlots() == 1) == (n == 1); break;
  case 'c': done = OwYoshiDay(g_ow.clock) >= (unsigned)n; break;
  default: done = true;
  }
  if (done || t == 1500) {
    printf("ow yoshi script f%u p%d %c%d %s: at %d,%d riding %d hp %d\n", g_ow.clock, me, op, n, done ? "done" : "STUCK",
           x - start * 16, g_ow.window_y0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos), riding, g_ow.hp[p].hp);
    fflush(stdout);
    op = 0;
  }
}
