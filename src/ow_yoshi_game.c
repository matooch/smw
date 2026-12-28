// Yoshis, the game side (ticket 171a): nests, feeding, the pen, and riding.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_yoshi_game.h"
#include "ow_edit.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_rng.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kNoteNone, kNoteEmptyNest, kNoteEgg, kNoteNoHome, kNoteFull, kNoteLaid, kNoteCard, kNoteFed, kNoteNotHungry, kNoteHatched,
       kNoteGrown, kNoteCalled, kNoteHungry, kNoteOneOut, kNoteDied };
enum { kNoteFrames = 240, kStroll = 5 };  // Tiles from the nest.

static bool Log(void) {
  static int enabled = -1;
  if (enabled < 0) enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

static void Tell(int player, int code, const OwYoshi *a) {
  g_ow.yoshis.note[player] = (OwYoshiNote){g_ow.clock, code, a ? a - g_ow.yoshis.rec : 0};
  if (Log()) printf("ow yoshi f%u p%d note %d id %u\n", g_ow.clock, player, code, a ? a->id : 0), fflush(stdout);
}

const char *OwYoshiNoteText(int player, uint32_t *color) {
  static char text[80];
  const OwYoshiNote *n = &g_ow.yoshis.note[player];
  const OwYoshi *a = &g_ow.yoshis.rec[n->rec % kYoshiMax];
  const char *name = OwYoshiName(a);
  if (!n->code || g_ow.clock - n->clock >= kNoteFrames) return NULL;
  *color = 0xffffffff;
  uint32_t day = OwYoshiDay(g_ow.clock);
  int days = a->born > day ? (int)(a->born - day) : 0;
  switch (n->code) {
  case kNoteEmptyNest: return "An empty nest. It wants\na spotted egg.";
  case kNoteEgg:
    snprintf(text, sizeof(text), days > 1 ? "The egg hatches in %d days." : days ? "The egg hatches tomorrow!" : "The egg is hatching!", days);
    return text;
  case kNoteNoHome: return "An egg needs a home: your\nhouse or a bed close by.";
  case kNoteFull: return "This home is full. A trough\nmakes room for 2, up to 6.";
  case kNoteLaid: return "The egg is warm and safe.\nIt hatches in 2 days.";
  case kNoteCard:
    if (a->stage == kYoshiBaby)
      snprintf(text, sizeof(text), "%s, a baby. Fed %d of %d:\n%s", name, a->meals, kYoshiMeals,
               OwYoshiWantsFood(a, g_ow.clock) ? "hungry!" : "full until tomorrow.");
    else
      snprintf(text, sizeof(text), "%s is %s. Health %d/%d.\n%s", name, OwYoshiTrait(a), OwYoshiHealth(a, g_ow.clock), kYoshiHp,
               OwYoshiFood(a, g_ow.clock) > 1 ? "Fed for days." : OwYoshiFood(a, g_ow.clock) ? "Fed for today." : "Too hungry to be ridden.");
    return text;
  case kNoteFed: snprintf(text, sizeof(text), "%s loves it!", name); return text;
  case kNoteNotHungry: snprintf(text, sizeof(text), "%s is full.", name); return text;
  case kNoteHatched: *color = 0xffffd23f; snprintf(text, sizeof(text), "%s has hatched!\nBring something to eat.", name); return text;
  case kNoteGrown: *color = 0xffffd23f; snprintf(text, sizeof(text), "%s is grown up!\nJump on to ride.", name); return text;
  case kNoteCalled: snprintf(text, sizeof(text), "%s comes home.", name); return text;
  case kNoteHungry: snprintf(text, sizeof(text), "%s is too hungry.\nFeed it first.", name); return text;
  case kNoteOneOut: {
    const OwYoshi *b = OwYoshiAway(&g_ow.yoshis, player);
    if (!b) return NULL;
    snprintf(text, sizeof(text), "%s is still out.\nBring it home first.", OwYoshiName(b));
    return text;
  }
  case kNoteDied: *color = 0xffff8080; snprintf(text, sizeof(text), "%s is gone.", name); return text;
  }
  return NULL;
}

// ---- At home and standing about.

static uint8_t At(int x, int y) { return OwTileAt(OwTileOf(x), OwTileOf(y) - g_ow.window_y0); }  // World pixels.
static bool Stands(int x, int y) { return !OwPassable(At(x, y)) || (OwOneWay(At(x, y)) && !(y & 15)); }

static void Feel(OwYoshi *a, int emote, int frames) { a->emote = emote, a->emote_left = frames; }

static void Dies(OwYoshi *a) {
  Tell(a->owner, kNoteDied, a);
  io_sound_ch1 = 32;
  if (Log()) printf("ow yoshi f%u id %u dies\n", g_ow.clock, a->id), fflush(stdout);
}

static void Falls(OwYoshi *a) {
  if (!OwPassable(At(a->x, a->y - 1))) a->y = (a->y - 1) & ~15;  // Someone put a block there: up it goes.
  a->vy = IntMin(a->vy + 1, 32);
  for (int i = 0; i < (a->vy + 7) / 8; i++) {
    if (Stands(a->x, a->y)) {
      a->vy = 0;
      break;
    }
    a->y++;
  }
}

// The way it wants to go: to someone it hopes to be fed by, back to the nest, or nowhere much.
static int Wish(const OwYoshi *a) {
  int home = a->home_x * 16 + 8;
  if (OwYoshiWantsFood(a, g_ow.clock))
    for (int p = 0; p < OwZoneSlots(); p++) {
      int dx = g_ow.window_x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 - a->x;
      int dy = g_ow.window_y0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 32 - a->y;
      if (abs(dx) < 72 && abs(dy) < 24) return abs(dx) < 18 ? 0 : dx < 0 ? -1 : 1;
    }
  if (abs(a->x - home) > kStroll * 16) return a->x < home ? 1 : -1;
  int roll = OwHash3(g_ow.seed ^ a->id, (int32_t)(g_ow.clock >> 7), 171) & 7;
  return roll == 1 ? 1 : roll == 2 ? -1 : 0;
}

static void Strolls(OwYoshi *a) {
  int dir = Wish(a), x = a->x + dir * 7;
  a->walking = 0;
  if (!dir || a->vy) return;
  a->facing_left = dir < 0;
  int tall = a->stage == kYoshiGrown ? 32 : 16;
  bool stop = !OwPassable(At(x, a->y - 1)) || !OwPassable(At(x, a->y - tall)) || !Stands(x, a->y) || OwLiquid(At(x, a->y - 1));
  if (stop) return;
  a->walking = 1;
  if (g_ow.clock & 1) a->x += dir;
}

static void StepOne(OwYoshi *a) {
  int c = OwTileOf(a->x) - g_ow.window_x0, r = OwTileOf(a->y) - g_ow.window_y0;
  if (c < 2 || c >= kOwWindowW - 2 || r < 2 || r >= kOwWindowH - 1 || a->stepped == g_ow.clock) return;
  a->stepped = g_ow.clock;
  if (a->emote_left) a->emote_left--;
  if (a->safe) a->safe--;
  if (a->stage == kYoshiEgg) {
    if (!OwYoshiHatch(a, g_ow.clock)) return;
    io_sound_ch1 = 7;
    Feel(a, kEmoteHeart, 120);
    Tell(a->owner, kNoteHatched, a);
  }
  if (a->place == kYoshiRidden) return;
  Falls(a);
  bool lava = At(a->x, a->y - 4) == kOwLava;
  if (a->place == kYoshiAtHome) {
    Strolls(a);
    if (lava || abs(a->x - (a->home_x * 16 + 8)) > kYoshiReach * 16 || abs(a->y - a->home_y * 16) > kYoshiRows * 16) OwYoshiHome(a);
  } else if (lava && !a->safe) {
    a->safe = 60;
    Feel(a, kEmoteFear, 60);
    if (OwYoshiWound(a, 3, g_ow.clock)) Dies(a);
  }
}

// ---- Riding. The record is the only Yoshi there is. While its owner rides it, the original game's sprite 0x35 stands for it in the
// rider's zone, in the slot his sprites_yoshi_slot_index names. That sprite is made from the record and ends with the ride, so
// copying a zone, or leaving one behind, can neither double a Yoshi nor lose one.

enum { kSpriteYoshi = 0x35, kHitDamage = 3 };
#define P8(p, var) (*SmwPlayerCtxByte(p, &(var)))
#define P16(p, var) (*(uint16 *)SmwPlayerCtxByte(p, &(var)))

static OwYoshi *RiddenBy(int player) {
  OwYoshi *a = OwYoshiAway(&g_ow.yoshis, player);
  return a && a->place == kYoshiRidden ? a : NULL;
}

// The slot of the sprite this player rides, or -1.
static int SpriteOf(int p) {
  int k = (P8(p, sprites_yoshi_slot_index) ? P8(p, sprites_yoshi_slot_index) : P8(p, yoshi_stray_yoshi_flag)) - 1;
  return k >= 0 && k < 12 && spr_current_status[k] && spr_spriteid[k] == kSpriteYoshi ? k : -1;
}

// Yoshis that SMW_OW_SPAWN=id,x,y and the shift test put there have no record.
static bool Loose(void) {
  static int loose = -1;
  if (loose < 0) loose = (getenv("SMW_OW_SPAWN") && strtol(getenv("SMW_OW_SPAWN"), NULL, 0) == kSpriteYoshi) || getenv("SMW_OW_SHIFT_TEST");
  return loose;
}

// The rider is at riding height already. False: every sprite slot is taken.
static bool Seat(const OwYoshi *a, int p) {
  static const uint8_t color[kYoshiColors] = {10, 8, 6, 4};  // Green, red, blue, yellow.
  uint8_t k = FindFreeNormalSpriteSlot_HighPriority();
  if (k & 0x80) return false;
  spr_current_status[k] = 8;
  spr_spriteid[k] = kSpriteYoshi;
  SetSprXPos(k, P16(p, player_xpos));
  SetSprYPos(k, P16(p, player_ypos) + 16);
  InitializeNormalSpriteRAMTables(k);
  spr_decrementing_table1fe2[k] = 4;
  spr_table15f6[k] = color[a->color];
  spr_table00c2[k] = 1;
  spr_table157c[k] = (P8(p, player_facing_direction) & 1) ^ 1;
  spr_table160e[k] = 0xff;
  spr_load_status_table_index[k] = 0xff;
  P8(p, player_riding_yoshi_flag) = 1;
  P8(p, sprites_yoshi_slot_index) = P8(p, yoshi_stray_yoshi_flag) = k + 1;
  return true;
}

static void Remove(int k) {
  uint8_t prey = spr_table160e[k];
  if (prey < 12 && prey != k) {
    if (spr_current_status[prey] == 7) spr_current_status[prey] = 0;
    else spr_table15d0[prey] = 0;  // On the tongue: it gets away.
  }
  spr_current_status[k] = 0;
}

// Its owner is off, wherever that is.
static void PutDown(OwYoshi *a, int p, int k) {
  if (k >= 0) Remove(k);
  if (P8(p, player_riding_yoshi_flag)) P16(p, player_ypos) += 16, P16(p, player_current_ypos) += 16;
  P8(p, player_riding_yoshi_flag) = P8(p, player_relative_yposition_during_screen_shake) = 0;
  P8(p, sprites_yoshi_slot_index) = P8(p, yoshi_stray_yoshi_flag) = P8(p, yoshi_carry_over_levels_flag) = 0;
  P8(p, yoshi_swallow_timer) = P8(p, timer_yoshi_tongue_is_out) = P8(p, timer_yoshi_tongue_init) = 0;
  P8(p, timer_yoshi_squatting) = P8(p, yoshi_ducking_flag) = P8(p, yoshi_key_in_mouth_flag) = 0;
  if (!a) return;
  bool home = abs(a->x - (a->home_x * 16 + 8)) <= kYoshiReach * 16 && abs(a->y - a->home_y * 16) <= kYoshiRows * 16;
  a->place = home ? kYoshiAtHome : kYoshiOut;
  a->vy = a->walking = 0;
  if (Log()) printf("ow yoshi f%u id %u put down at %d,%d %s\n", g_ow.clock, a->id, a->x, a->y, home ? "home" : "out"), fflush(stdout);
}

void OwYoshiLeave(int p) {
  OwYoshi *a = RiddenBy(OwZonePlayer(p));
  if (a) PutDown(a, p, SpriteOf(p));
}

static bool InFort(int player) {
  const OwFortMan *m = &g_ow.forts.man[player];
  return m->fort && m->room;
}

// The loaded zone's player lands on his own Yoshi.
static void Mount(int p) {
  if (P8(p, player_current_state) || !P8(p, player_in_air_flag) || (int8)P8(p, player_yspeed) < 0 || P8(p, player_riding_yoshi_flag) ||
      P8(p, player_carrying_something_flag1) || P8(p, player_carrying_something_flag2) || !SmwCoopPlayerAlive(p))
    return;
  OwYoshis *t = &g_ow.yoshis;
  int player = OwZonePlayer(p), top = g_ow.window_y0 * 16;
  int x = g_ow.window_x0 * 16 + (int16)P16(p, player_xpos) + 8, feet = top + (int16)P16(p, player_ypos) + 32;
  for (int i = 0; i < kYoshiMax; i++) {
    OwYoshi *a = &t->rec[i];
    if (a->stage != kYoshiGrown || a->place == kYoshiRidden || a->owner != player || a->safe || abs(a->x - x) > 12 ||
        feet < a->y - 20 || feet > a->y - 2)
      continue;
    OwYoshi *out = OwYoshiAway(t, player);
    if (!OwYoshiFood(a, g_ow.clock) || (out && out != a)) {
      a->safe = 60;
      Feel(a, kEmoteAnger, 60);
      io_sound_ch1 = 42;
      Tell(player, out && out != a ? kNoteOneOut : kNoteHungry, a);
      return;
    }
    uint16_t y = P16(p, player_ypos);
    P16(p, player_ypos) = a->y - 48 - top;
    if (!Seat(a, p)) {  // Full of enemies: he stands beside it.
      P16(p, player_ypos) = y;
      return;
    }
    P16(p, player_current_ypos) = P16(p, player_ypos);
    P8(p, player_xspeed) = P8(p, player_yspeed) = 0;
    P8(p, timer_yoshi_squatting) = 12;
    spr_decrementing_table163e[SpriteOf(p)] = 32;
    io_sound_ch2 = 2;
    io_sound_ch3 = 31;
    a->place = kYoshiRidden;
    if (Log()) printf("ow yoshi f%u id %u ridden by p%d\n", g_ow.clock, a->id, player), fflush(stdout);
    return;
  }
}

// Start of a zone's frame: a merge, or a window loaded anew, has left the rider without his sprite.
static void Reseat(void) {
  for (int p = 0; p < OwZoneSlots(); p++) {
    OwYoshi *a = RiddenBy(OwZonePlayer(p));
    if (!a) continue;
    if (g_ow.arena) PutDown(a, p, -1);
    else if (P8(p, player_riding_yoshi_flag) && SpriteOf(p) < 0 && !Seat(a, p)) PutDown(a, p, -1);
  }
}

// SMW_OW_LOG=1: every ridden Yoshi of this zone has one sprite, and every sprite one record.
static void Count(void) {
  static unsigned frames;
  int sprites = 0, riders = 0;
  for (int k = 0; k < 12; k++) sprites += spr_current_status[k] && spr_spriteid[k] == kSpriteYoshi;
  for (int p = 0; p < OwZoneSlots(); p++) riders += RiddenBy(OwZonePlayer(p)) != NULL && SpriteOf(p) >= 0;
  int ridden = 0;
  for (int p = 0; p < OwZoneSlots(); p++) ridden += RiddenBy(OwZonePlayer(p)) != NULL;
  const char *why = OwYoshiCheck(&g_ow.yoshis);
  if (sprites != riders || riders != ridden || why)
    printf("ow yoshi f%u MISMATCH: %d sprites, %d riders, %d ridden %s\n", g_ow.clock, sprites, riders, ridden, why ? why : ""), fflush(stdout);
  if (++frames % 600 == 0) printf("ow yoshi f%u counted %u frames\n", g_ow.clock, frames), fflush(stdout);
}

void OwYoshiAfter(void) {
  if (!g_ow.active || misc_game_mode != 20 || Loose()) return;
  uint16_t keep = 0;
  for (int p = 0; p < OwZoneSlots(); p++) {
    int player = OwZonePlayer(p), k = SpriteOf(p);
    OwYoshi *a = RiddenBy(player);
    if (!a) {
      if (P8(p, player_riding_yoshi_flag)) PutDown(NULL, p, k);
    } else if (P8(p, player_riding_yoshi_flag) && k >= 0 && !InFort(player) && P8(p, player_current_state) != 9) {
      a->x = g_ow.window_x0 * 16 + (int16)P16(p, player_xpos) + 8;
      a->y = g_ow.window_y0 * 16 + (int16)P16(p, player_ypos) + 48;
      a->facing_left = !(P8(p, player_facing_direction) & 1);
    } else {
      bool hit = k >= 0 && spr_table00c2[k] == 2;
      PutDown(a, p, k);  // Going into a stronghold it stays at the last place outside.
      if (hit) {
        a->safe = 60;
        Feel(a, kEmoteFear, 90);
        if (OwYoshiWound(a, kHitDamage, g_ow.clock)) Dies(a);
      }
    }
    if (!g_ow.arena) Mount(p);
    if (RiddenBy(player) && SpriteOf(p) >= 0) keep |= 1 << SpriteOf(p);
  }
  for (int k = 0; k < 12; k++)  // After a split, the Yoshi of whoever went the other way.
    if (spr_current_status[k] && spr_spriteid[k] == kSpriteYoshi && !(keep >> k & 1)) Remove(k);
  if (Log()) Count();
}

void OwYoshiScorch(int player) {
  OwYoshi *a = RiddenBy(player);
  if (a && OwYoshiWound(a, 2, g_ow.clock)) Dies(a);
}

void OwYoshiStep(void) {
  if (!Loose()) Reseat();
  if (g_ow.arena) return;
  for (int i = 0; i < kYoshiMax; i++)
    if (OwYoshiAlive(&g_ow.yoshis.rec[i])) StepOne(&g_ow.yoshis.rec[i]);
}

// ---- By hand.

static bool HomeAt(int x, int y, int *troughs) {
  bool home = false;
  *troughs = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    int house = g_ow.claims.house[p];
    if (!house) continue;
    OwVillage v = OwVillageAt(g_ow.seed, g_ow.claims.left[p]);
    if (house <= v.count && x >= v.houses[house - 1].left - kYoshiReach && x <= v.houses[house - 1].right + kYoshiReach && abs(y - v.floor) <= kYoshiRows)
      home = true;
  }
  for (int i = -kYoshiReach; i <= kYoshiReach; i++)
    for (int j = -kYoshiRows; j <= kYoshiRows; j++) {
      uint8_t t = OwTileAt(x + i, y + j - g_ow.window_y0);
      home |= t == kMatBed;
      *troughs += t == kMatTrough;
    }
  return home;
}

static void UseNest(int player, OwInv *v, int x, int y) {
  OwYoshis *t = &g_ow.yoshis;
  OwYoshi *a = OwYoshiEggAt(t, x, y);
  if (a) {
    Tell(player, kNoteEgg, a);
    return;
  }
  if (OwInvSelectedItem(v) != kYoshiSpottedEgg) {
    a = OwYoshiAway(t, player);
    if (a && a->place == kYoshiOut && abs(a->home_x - x) <= kYoshiReach && abs(a->home_y - y) <= kYoshiRows) {
      OwYoshiHome(a);
      Feel(a, kEmoteHeart, 90);
      io_sound_ch1 = 14;
      Tell(player, kNoteCalled, a);
    } else {
      Tell(player, kNoteEmptyNest, NULL);
    }
    return;
  }
  int troughs;
  if (!HomeAt(x, y, &troughs)) {
    Tell(player, kNoteNoHome, NULL);
  } else if (OwYoshiHousehold(t, x, y) >= OwYoshiRoom(troughs) || !(a = OwYoshiLay(t, g_ow.seed, player, x, y, g_ow.clock))) {
    Tell(player, kNoteFull, NULL);
  } else {
    OwInvTakeSelected(v);
    io_sound_ch1 = 14;
    Tell(player, kNoteLaid, a);
    if (Log()) printf("ow yoshi f%u id %u laid at %d,%d color %d\n", g_ow.clock, a->id, x, y, a->color), fflush(stdout);
  }
}

bool OwYoshiUse(int p, const OwUse *target) {
  if (g_ow.arena) return false;
  int player = OwZonePlayer(p), tx, ty;
  OwInv *v = &g_ow.inv[p];
  int px = g_ow.window_x0 * 16 + (int16)player_xpos + 8, feet = g_ow.window_y0 * 16 + (int16)player_ypos + (player_riding_yoshi_flag ? 48 : 32);
  bool aimed = g_ow.acts[p].aimed == kOwAimPointer;
  if (aimed && !OwPlayerTarget(p, &tx, &ty)) return false;
  int item = OwInvSelectedItem(v);
  if (!OwItemIsBlock(item)) {  // The hungriest first, then the nearest.
    OwYoshi *best = NULL;
    int best_score = 1 << 20;
    for (int i = 0; i < kYoshiMax; i++) {
      if (target && (target->kind != kUseYoshi || target->index != i)) continue;
      OwYoshi *a = &g_ow.yoshis.rec[i];
      if ((a->stage != kYoshiBaby && a->stage != kYoshiGrown) || a->place == kYoshiRidden) continue;
      int cx = aimed ? (g_ow.window_x0 + tx) * 16 + 8 : px, cy = aimed ? (g_ow.window_y0 + ty) * 16 + 16 : feet;
      int dx = abs(a->x - cx), dy = a->y - cy;
      if (dx > (aimed ? 14 : 24) || dy < (aimed ? -8 : -20) || dy > (a->stage == kYoshiGrown || !aimed ? 20 : 8)) continue;
      int score = dx + (OwYoshiWantsFood(a, g_ow.clock) ? 0 : 1000);
      if (score < best_score) best = a, best_score = score;
    }
    if (best) {
      int fed = OwYoshiFeed(best, item, g_ow.clock);
      if (fed >= kFeedYes) {
        OwInvTakeSelected(v);
        Feel(best, kEmoteHeart, 120);
        io_sound_ch1 = fed == kFeedGrown ? 10 : 6;
        if (Log()) printf("ow yoshi f%u id %u fed by p%d: stage %d meals %d\n", g_ow.clock, best->id, player, best->stage, best->meals), fflush(stdout);
      }
      Tell(player, fed == kFeedGrown ? kNoteGrown : fed == kFeedYes ? kNoteFed : fed == kFeedFull ? kNoteNotHungry : kNoteCard, best);
      return true;
    }
  }
  int c = OwTileOf(px), r = OwTileOf(feet - 1), x0 = c - 1, x1 = c + 1, y0 = r, y1 = r;
  if (target) x0 = x1 = target->x;
  if (aimed) x0 = x1 = g_ow.window_x0 + tx, y0 = y1 = g_ow.window_y0 + ty;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++)
      if (OwTileAt(x, y - g_ow.window_y0) == kMatNest) {
        UseNest(player, v, x, y);
        return true;
      }
  return false;
}

// SMW_OW_RAISE=n (debug, both peers alike): each player has a grown Yoshi beside the start, and there are a bed, a trough, a free
// nest, an egg and food. 2: they are hungry. 3: six of them share the first player's fenced pen. 4: lava
// to the right, which no save takes. 5: badly hurt. 6: a pond there.
void OwYoshiBoot(void) {
  int raise = getenv("SMW_OW_RAISE") ? atoi(getenv("SMW_OW_RAISE")) : 0;
  OwYoshis *t = &g_ow.yoshis;
  for (int i = 0; Log() && i < kYoshiMax; i++)
    if (t->rec[i].stage)
      printf("ow yoshi loaded id %u stage %d place %d owner %d at %d,%d meals %d wound %d\n", t->rec[i].id, t->rec[i].stage, t->rec[i].place,
             t->rec[i].owner, t->rec[i].x, t->rec[i].y, t->rec[i].meals, t->rec[i].wound), fflush(stdout);
  if (!raise || t->last_id) return;
  int x0 = g_ow.spawn_x, floor = g_ow.window_y0 + 16;
  if (getenv("SMW_OW_FINDFORT") || (getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 174)) {  // Beside the start, and nothing is built.
    OwYoshi *a = OwYoshiLay(t, g_ow.seed, 0, x0 + 2, floor - 1, g_ow.clock);
    a->stage = kYoshiGrown, a->meals = kYoshiMeals, a->born = 0, a->fed = OwYoshiDay(g_ow.clock) + kYoshiFullDays;
    return;
  }
  for (int x = x0 - 14; x <= x0 + 14; x++)
    for (int y = floor - 8; y <= floor; y++)
      OwStoreSet(&g_ow.edits, x, y, y < floor ? kMatAir : kMatGrass);
  OwStoreSet(&g_ow.edits, x0 - 3, floor - 1, kMatBed);
  OwStoreSet(&g_ow.edits, x0 - 5, floor - 1, kMatTrough);
  OwStoreSet(&g_ow.edits, x0 - 7, floor - 1, kMatTrough);
  OwStoreSet(&g_ow.edits, x0 + 2, floor - 1, kMatNest);
  if (raise == 3) OwStoreSet(&g_ow.edits, x0 + 1, floor - 1, kMatFence), OwStoreSet(&g_ow.edits, x0 + 14, floor - 1, kMatFence);
  for (int i = 0; i < (raise == 3 ? 6 : 4); i++) {
    int x = x0 + 4 + i * 2 - (raise == 3) * 2;
    OwYoshi *a = OwYoshiLay(t, g_ow.seed, raise == 3 ? 0 : i, x, floor - 1, g_ow.clock);
    a->stage = kYoshiGrown, a->meals = kYoshiMeals, a->born = 0;
    if (raise == 5) a->wound = kYoshiHp - 1, a->hurt = g_ow.clock;
    a->fed = raise == 2 ? 0 : OwYoshiDay(g_ow.clock) + kYoshiFullDays;
    OwStoreSet(&g_ow.edits, x, floor - 1, kMatNest);
  }
  for (int x = x0 + 18; (raise == 4 || raise == 6) && x < x0 + (raise == 6 ? 30 : 24); x++)
    for (int y = floor - 8; y < floor + 5; y++)
      OwStoreSet(&g_ow.edits, x, y, y < floor ? kMatAir : raise == 6 && y < floor + 4 ? kMatWater : raise == 4 && y < floor + 2 ? kMatLava : kMatStone);
  for (int p = 0; p < kOwPlayers; p++) {
    g_ow.inv[p].item[0] = kYoshiSpottedEgg, g_ow.inv[p].count[0] = 1;
    g_ow.inv[p].item[1] = 110, g_ow.inv[p].count[1] = 20;
    g_ow.inv[p].item[2] = kYoshiHatchFeed, g_ow.inv[p].count[2] = 5;
  }
}
