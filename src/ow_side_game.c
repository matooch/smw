// The fights of the side strongholds after the lookout (ticket 279), the game side. See ow_side.h.
#include <stdlib.h>
#include "ow_side.h"
#include "ow_boss_line.h"
#include "ow_edit.h"
#include "ow_items.h"
#include "ow_mode.h"
#include "ow_spawn.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kLakitu = 0x1E, kLakituCloud = 0x87, kSpiny = 0x13, kSpinyEgg = 0x14 };

// ---- The cloud guy.

static bool InCloud(int x, int head, int feet) {
  for (int c = 0; c < kNestClouds; c++)
    if (x + 7 > kNestCloud[c].x && x - 7 < kNestCloud[c].x + kNestCloudWide && feet > kNestCloud[c].y && head < kNestCloud[c].y + 16) return true;
  return false;
}

void OwSideMeet(OwBoss *b, int player, int x, int feet) {
  int head = feet - (player_current_power_up && !player_ducking_flag ? 26 : 14), gust = OwCloudGuyGust(b), to = x + gust;
  if (gust && to > 10 && to < OwBossWidth(b) - 10 && !InCloud(to, head, feet)) player_xpos += gust;
  if (!b->calm[player] && OwCloudGuyBolt(b, x, feet) && !(b->spots >> player & 1)) {
    b->spots |= 1 << player;
    OwPlayerHurt(kOwBossDefs[b->kind].heavy);
    if (!(OwBossAlive(b) >> player & 1)) return;
  }
  for (int i = 0; i < kOwBossShots; i++) {  // Spines on top: no stomping.
    const OwBossShot *s = &b->shot[i];
    if (!s->life || abs(x - s->x) >= 12 || feet <= b->spot[i] - 12 || head >= b->spot[i]) continue;
    OwPlayerHurt(OwContactDamage(kSpiny));
    if (!(OwBossAlive(b) >> player & 1)) return;
  }
}

bool OwSideToolHit(OwBoss *b, int x, int y, int w, int h) {
  bool touched = false;
  for (int i = 0; i < kOwBossShots; i++) {
    OwBossShot *s = &b->shot[i];
    if (s->life && x < s->x + 8 && x + w > s->x - 8 && y < b->spot[i] && y + h > b->spot[i] - 16) s->life = 0, touched = true;
  }
  return touched;
}

// One line of a stock 16 x 16 picture, its top left corner at cx, top, `scale` times as large.
static void Stock(const Line *l, int cx, int top, uint8_t id, int tile, int row, int scale, bool flip, uint32_t tint) {
  int y = l->y - top;
  if (y < 0 || y >= 16 * scale) return;
  for (int x = 0; x < 16 * scale; x++) {
    uint32_t rgb = OwSpritePixel(id, tile, row, flip ? 15 - x / scale : x / scale, y / scale);
    if (rgb) Dot(l, cx + x, tint ? tint : rgb);
  }
}

static void Egg(const Line *l, int cx, int feet, bool turn) {  // Four times the same quarter.
  int y = l->y - feet + 16;
  for (int x = 0; x < 16 && (unsigned)y < 16; x++) {
    uint32_t rgb = OwSpritePixel(kSpinyEgg, turn ? 0x194 : 0x184, 4, x < 8 ? x : 15 - x, y < 8 ? y : 15 - y);
    if (rgb) Dot(l, cx - 8 + x, rgb);
  }
}

static bool Oval(int x, int y, int rx, int ry) { return x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry; }

// The thundercloud over what it will strike, and then the bolt.
static void Thunder(const Line *l, int cx, int ground, int timer, bool strikes) {
  int top = ground - 64, grow = strikes ? 60 : timer, y = l->y - top;
  for (int x = -34; x <= 34; x++) {
    int w = 10 + grow / 3;
    if (abs(x) <= w && (Oval(x, y, w, 9) || Oval(x + w / 3, y + 6, w / 2, 8) || Oval(x - w / 3, y + 5, w / 3 + 2, 7)))
      Dot(l, cx + x, y > 5 ? 0x282838 : y < -6 ? 0x787890 : 0x484860);
  }
  if (!strikes) {
    // Keep both ends of the strike visible between flashes, even on pale platforms.
    static const char *const spark[] = {
      "...##..", "..#w#..", ".#wY#..", ".#wY##.", "#wYYYr#",
      ".##Yr#.", "..#Y#..", "..#r#..", "..##...",
    };
    int v = l->y - ground + 10;
    if ((unsigned)v < 9)
      for (int i = -2; i <= 2; i++)
        for (int u = 0; u < 7; u++) {
          char c = spark[v][u];
          if (c != '.') Dot(l, cx + i * 16 + u - 3, c == '#' ? 0x281838 : c == 'w' ? 0xffffff :
                            c == 'r' ? 0xec6028 : timer & 4 ? 0xfff078 : 0xffb028);
        }
    return;
  }
  if (y < 6 || l->y >= ground) return;
  for (int k = -1; k <= 1; k++) {
    int bend = abs((y + k * 9 + timer / 3 * 7 + 90) % 24 - 12) - 6;
    for (int x = -4; x <= 4; x++)
      if (abs(x) < (k ? 2 : 4)) Dot(l, cx + k * 20 + bend + x, abs(x) < 2 ? 0xffffff : 0xffe040);
  }
}

static void CloudGuyLine(const Line *l, const OwBoss *b, int left) {
  int x = left + (b->body[0].x >> 4), y = b->body[0].y >> 4, dir = b->body[0].dir, t = b->timer, egg = OwCloudGuyEgg(b);
  if (b->state == kBossTremble || b->state == kBossLand) Thunder(l, left + b->body[1].x, b->body[1].y, t, b->state == kBossLand);
  for (int i = 0; i < kOwBossShots; i++) {
    const OwBossShot *s = &b->shot[i];
    if (!s->life || (s->life < 20 && t & 4)) continue;
    if (s->hit) Stock(l, left + s->x - 8, b->spot[i] - 16, kSpiny, t & 8 ? 0x180 : 0x182, 4, 1, s->vx > 0, 0);
    else Egg(l, left + s->x, b->spot[i], t & 4);
  }
  if (b->state == kBossCharge)  // The wind, in streaks across the room.
    for (int i = 0; i < 12; i++) {
      int wide = OwBossWidth(b), at = (i * 97 + t * 7) % (wide + 60) - 60;
      if (l->y == -12 - i * 13) for (int u = 0; u < 44; u++) if (at + u >= 0 && at + u < wide) Dot(l, left + (dir > 0 ? at + u : wide - 1 - at - u), u < 10 ? 0xa8d0f0 : 0xffffff);
    }
  bool laugh = b->state == kBossDizzy, away = b->state == kBossBeaten;
  if (laugh) y += abs(t % 12 - 6) / 2 - 2;
  if (away) y -= t * t / 24, x += t & 2 ? 2 : -2;
  if (away && t > 60 && t & 2) return;
  uint32_t flash = b->flash & 2 ? 0xffffff : 0;
  int puff = b->state == kBossCrouch ? t / 8 : b->state == kBossCharge ? 5 : 0, bob = g_ow.clock >> 3 & 3;
  static const int8_t kPuffs[4][2] = {{-9, 1}, {7, 0}, {-5, 5}, {3, 6}};
  // He sits in it: he first, then the cloud over his lower half.
  Stock(l, x - 16, y - 62, kLakitu, egg ? 0x1A8 : 0x1EC, 4, 2, dir > 0, flash);
  Stock(l, x - 16, y - 46, kLakitu, 0x1EE, 4, 2, dir > 0, flash);
  for (int i = 0; i < 4; i++)
    Stock(l, x - 16 + 2 * (kPuffs[i][0] + (i == bob)) + (i & 1 ? puff : -puff), y - 42 + kPuffs[i][1], kLakituCloud, 0x60, 0, 2, false, flash);
  for (int i = -1; i <= 1; i += 2)  // The cloud's own face.
    for (int u = -2; u <= 2; u++) {
      int v = l->y - y + 20;
      if (laugh ? v == abs(u) : abs(u) < 2 && v >= -4 && v < 3) Dot(l, x + i * 8 + u, 0x202030);
    }
  if (puff) for (int u = -9; u <= 9; u++) if (Oval(u, l->y - y + 12, 3 + puff, 2 + puff / 2)) Dot(l, x + u, Oval(u, l->y - y + 12, 1 + puff, puff / 2 + 1) ? 0x303848 : 0x202030);
  if (egg) Egg(l, x + dir * 18, y - 54 + egg / 6, t & 4);
  if (laugh)  // Ha, ha: it is time.
    for (int i = 0; i < 2; i++) {
      static const char *const ha[7] = {"#.#..#.", "#.#.#.#", "#.#.#.#", "###.###", "#.#.#.#", "#.#.#.#", "#.#.#.#"};
      int at = (t + i * 22) % 44, v = l->y - (y - 62 - at / 3), side = i ? 26 : -40;
      for (int u = 0; u < 14 && (unsigned)v < 14; u++) if (ha[v / 2][u / 2] == '#') Dot(l, x + side + u, 0xffed56);
    }
}

void OwSideLine(const Line *l, const OwBoss *b, int left) {
  if (b->kind == kOwBossSwarm) {
    if (b->state == kBossCrouch) {
      int x, y, dir = b->body[0].dir;
      OwSwarmFish(b, 0, &x, &y);
      OwBossRushLine(l, left + x + dir * 8, y, dir, b->timer);
    }
    for (int i = 0, x, y; i < OwSwarmSize(b); i++) {
      OwSwarmFish(b, i, &x, &y);
      bool flash = b->flash & 2 || (b->state == kBossCrouch && b->timer > 26 && (b->timer & 4));
      Stock(l, left + x - 8, y - 8, 0x15, (b->timer + i * 3) & 8 ? 0x167 : 0x169, 2, 1,
            b->state == kBossWalk ? x < b->body[0].x / 16 : b->body[0].dir > 0, flash ? 0xffffff : 0);
    }
    return;
  }
  CloudGuyLine(l, b, left);
}

// ---- The test player: a sword in hand, for SMW_OW_SCRIPT=218 and its kin.

void OwSideScript(int slot, const OwBoss *b, unsigned t, uint32_t *pad) {
  enum { kRight = 0x80, kLeft = 0x40, kJump = 1 };
  int player = OwZonePlayer(slot), x = b->px[player], feet = b->py[player], wide = OwBossWidth(b), bx = b->body[0].x >> 4;
  if (b->kind == kOwBossSwarm) {
    // Swim over the right gunwale. Take cover beside the pillar, then strike the scattered fish.
    if (x > 350) *pad = kLeft | (t % 32 < 24);
    else *pad = (x > 307 ? kLeft : kRight) | (t % 24 == 1 ? kPadBreak : 0);
    return;
  }
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag) != 0, strike = false, jump = false;
  int to = (b->attacks - b->step + 3) / 3 & 1 ? 272 : 144, side = player & 1 ? 1 : -1;  // Where he will laugh.
  if (b->state == kBossDizzy) to = bx + side * 32, strike = abs(x - bx) < 52;
  else to += side * 64;
  for (int i = 0; i < kOwBossShots; i++) {
    const OwBossShot *s = &b->shot[i];
    int d = s->x - x;
    if (!s->life || b->spot[i] < feet - 60 || abs(d) > 48) continue;
    if (s->hit && b->spot[i] > feet - 24) strike |= abs(d) < 34, to = abs(d) > 30 ? x + (d > 0 ? 1 : -1) * 4 : x - (d > 0 ? 1 : -1) * 20;
    else if (!s->hit && abs(d) < 26) to = x - (d > 0 ? 1 : -1) * 40;
  }
  if (b->state == kBossTremble && abs(x - b->body[1].x) < 48) to = b->body[1].x + (b->body[1].x < wide / 2 ? 80 : -80);
  if (to < 20 || to > wide - 20) jump = true;
  if (to > x + 4) *pad |= kRight;
  if (to < x - 4) *pad |= kLeft;
  if (strike && t % 24 < 2) {
    int face = b->state == kBossDizzy ? bx - x : 0;
    for (int i = 0; i < kOwBossShots && !face; i++) if (b->shot[i].life && abs(b->shot[i].x - x) < 34) face = b->shot[i].x - x;
    if (face) *pad = (*pad & ~(kRight | kLeft)) | (face > 0 ? kRight : kLeft);
    if (t % 24 == 1) *pad |= kPadBreak;
  }
  if (jump && !air && t % 8 < 4) *pad |= kJump;
}
