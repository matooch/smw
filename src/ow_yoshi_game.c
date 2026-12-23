// Yoshis, the game side (ticket 171a): nests, feeding, the pen, and riding.
#include <stdio.h>
#include <stdlib.h>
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

void OwYoshiStep(void) {
  if (g_ow.arena) return;
  for (int i = 0; i < kYoshiMax; i++)
    if (OwYoshiAlive(&g_ow.yoshis.rec[i])) StepOne(&g_ow.yoshis.rec[i]);
}

// ---- By hand.

static bool HomeAt(int x, int y, int *troughs) {
  bool home = false;
  *troughs = 0;
  for (int p = 0; p < 4; p++) {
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

bool OwYoshiUse(int p) {
  if (g_ow.arena) return false;
  int player = OwZonePlayer(p), tx, ty;
  OwInv *v = &g_ow.inv[p];
  int px = g_ow.window_x0 * 16 + (int16)player_xpos + 8, feet = g_ow.window_y0 * 16 + (int16)player_ypos + 32;
  bool aimed = g_ow.acts[p].aimed;
  if (aimed && !OwPlayerTarget(p, &tx, &ty)) return false;
  int item = OwInvSelectedItem(v);
  if (!OwItemIsBlock(item)) {  // The hungriest first, then the nearest.
    OwYoshi *best = NULL;
    int best_score = 1 << 20;
    for (int i = 0; i < kYoshiMax; i++) {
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
// nest, an egg and food. 2: they are hungry. 3: six of them share the first player's pen.
void OwYoshiBoot(void) {
  int raise = getenv("SMW_OW_RAISE") ? atoi(getenv("SMW_OW_RAISE")) : 0;
  OwYoshis *t = &g_ow.yoshis;
  if (!raise || t->last_id) return;
  int x0 = g_ow.spawn_x, floor = g_ow.window_y0 + 16;
  for (int x = x0 - 14; x <= x0 + 14; x++)
    for (int y = floor - 8; y <= floor; y++)
      OwStoreSet(&g_ow.edits, x, y, y < floor ? kMatAir : kMatGrass);
  OwStoreSet(&g_ow.edits, x0 - 3, floor - 1, kMatBed);
  OwStoreSet(&g_ow.edits, x0 - 5, floor - 1, kMatTrough);
  OwStoreSet(&g_ow.edits, x0 - 7, floor - 1, kMatTrough);
  OwStoreSet(&g_ow.edits, x0 + 2, floor - 1, kMatNest);
  for (int i = 0; i < (raise == 3 ? 6 : 4); i++) {
    int x = x0 + 4 + i * 2 - (raise == 3) * 2;
    OwYoshi *a = OwYoshiLay(t, g_ow.seed, raise == 3 ? 0 : i, x, floor - 1, g_ow.clock);
    a->stage = kYoshiGrown, a->meals = kYoshiMeals, a->born = 0;
    a->fed = raise == 2 ? 0 : OwYoshiDay(g_ow.clock) + kYoshiFullDays;
    OwStoreSet(&g_ow.edits, x, floor - 1, kMatNest);
  }
  for (int p = 0; p < 4; p++) {
    g_ow.inv[p].item[0] = kYoshiSpottedEgg, g_ow.inv[p].count[0] = 1;
    g_ow.inv[p].item[1] = 110, g_ow.inv[p].count[1] = 20;
    g_ow.inv[p].item[2] = kYoshiHatchFeed, g_ow.inv[p].count[2] = 5;
  }
}
