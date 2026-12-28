// The ghosts of a haunted home, and how it looks (ticket 088c). How many are beaten is in the shared state, so leaving, another
// zone or a rollback changes nothing: a zone that comes near makes those that are left.
#include "ow_haunt_game.h"
#include <stdio.h>
#include <stdlib.h>
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "ow_folk_game.h"
#include "ow_level.h"
#include "ow_zones.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kBoo = 0x37, kSlots = 12, kComes = 20, kGoes = 28, kStray = 3 };  // Columns; kStray: how far out of the house they float.

static bool Log(void) {
  static int enabled = -1;
  if (enabled < 0) enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

void OwHauntMorningStep(void) {
  uint32_t day = g_ow.clock / kOwDayFrames;
  OwHaunts *all = &g_ow.towns.haunts;
  if (all->day == day) return;
  const char *chance = getenv("SMW_OW_HAUNT");  // Debug: percent instead of 15. Set it the same on both machines.
  OwHauntMorning(&g_ow.towns, &g_ow.folks, &g_ow.edits, &g_ow.claims, &g_ow.beds, g_ow.seed, day, chance ? atoi(chance) : kHauntChance);
  for (int i = 0; Log() && i < kHauntMax; i++)
    if (all->rec[i].state)
      printf("ow haunt f%u day %u home %d of %d at %d,%d since %u state %d ghosts %d\n", g_ow.clock, day, all->rec[i].home, all->rec[i].left,
             all->rec[i].x, all->rec[i].y, all->rec[i].since, all->rec[i].state, all->rec[i].ghosts), fflush(stdout);
}

// This zone's living players at most `reach` columns from the house.
static unsigned Players(const OwHaunt *h, int reach) {
  unsigned mask = 0;
  for (int p = 0; p < (g_simultaneous_coop ? OwZoneSlots() : 1); p++) {
    if (!SmwCoopPlayerAlive(p) || *SmwPlayerCtxByte(p, &player_current_state) == 9) continue;
    int x = g_ow.window_x0 + ((*(int16 *)SmwPlayerCtxByte(p, &player_xpos) + 8) >> 4);
    int y = g_ow.window_y0 + ((*(int16 *)SmwPlayerCtxByte(p, &player_ypos) + 32) >> 4);
    if (x >= h->x + h->west - reach && x <= h->x + h->east + reach && abs(y - h->y) <= 24) mask |= 1u << OwZonePlayer(p);
  }
  return mask;
}

// They are the house's: whatever they are after, they float no further than this.
static void KeepNear(int k, const OwHaunt *h) {
  int x = (int16)GetSprXPos(k), y = (int16)GetSprYPos(k);
  int left = (h->x + h->west - kStray - g_ow.window_x0) * 16, right = (h->x + h->east + kStray - g_ow.window_x0) * 16;
  int top = (h->y + h->up - 2 - g_ow.window_y0) * 16, bottom = (h->y + h->down - g_ow.window_y0) * 16;
  int nx = IntMax(left, IntMin(x, right)), ny = IntMax(top, IntMin(y, bottom));
  if (nx != x) spr_xspeed[k] = 0;
  if (ny != y) spr_yspeed[k] = 0;
  if (nx != x || ny != y) SetSprXYPos(k, nx, ny);
}

static void Cleared(const OwHaunt *h) {
  for (int i = 0; g_ow.town.count && g_ow.town.left == h->left && i < g_ow.town.count; i++) {
    OwFolk *f = g_ow.town.actors[i].state == kNpcGone ? NULL : OwFolkGet(&g_ow.folks, h->left, i);
    for (int p = 0; f && p < kOwPlayers; p++)
      if (h->helpers >> p & 1) OwFolkWarm(f, p, 4);
  }
  io_sound_ch3 = 10;
}

void OwHauntStep(void) {
  OwHaunts *all = &g_ow.towns.haunts;
  uint32_t day = g_ow.clock / kOwDayFrames;
  bool night = OwIsNight(g_ow.clock) && !g_ow.arena;
  uint8_t here[kHauntMax] = {0};
  for (int k = 0; k < kSlots; k++) {
    int tag = g_ow.ghost[k] - 1, status = spr_current_status[k];
    if (tag < 0) continue;
    OwHaunt *h = &all->rec[tag >> 2];
    int ghost = tag & 3;
    if (!status || spr_spriteid[k] != kBoo) {  // Unloaded, not beaten.
      g_ow.ghost[k] = 0;
    } else if (status != 1 && status != 8) {
      g_ow.ghost[k] = 0;
      if (h->state != kHauntHaunted || !night) continue;
      bool last = OwHauntBeat(h, ghost, Players(h, kGoes), g_ow.clock);
      if (last) Cleared(h);
      if (Log())
        printf("ow haunt f%u home %d of %d ghost %d beaten, %d of %d, helpers %d%s\n", g_ow.clock, h->home, h->left, ghost, __builtin_popcount(h->beaten), h->ghosts,
               h->helpers, last ? ", cleared" : ""), fflush(stdout);
    } else if (h->state != kHauntHaunted || !night || OwHauntBeaten(h, day) >> ghost & 1 || !Players(h, kGoes)) {
      spr_current_status[k] = g_ow.spr_hp[k] = 0;
      g_ow.ghost[k] = 0;
    } else {
      KeepNear(k, h);
      here[tag >> 2] |= 1 << ghost;
    }
  }
  if (!night) return;
  for (int i = 0; i < kHauntMax; i++) {
    const OwHaunt *h = &all->rec[i];
    if (h->state != kHauntHaunted || !Players(h, kComes)) continue;
    for (int ghost = 0; ghost < h->ghosts; ghost++) {
      if ((here[i] | OwHauntBeaten(h, day)) >> ghost & 1) continue;
      // From the end of the room that is further from the first player, so that nobody finds one on top of them.
      int west = h->x + h->west - g_ow.window_x0, east = h->x + h->east - g_ow.window_x0, row = h->y + h->down - g_ow.window_y0 - 1 - (ghost & 1);
      int col = (int16)player_xpos / 8 < west + east ? east - ghost : west + ghost;
      if (col < 0 || col >= kOwWindowW || row < 0 || row >= kOwWindowH) continue;
      uint8_t k = FindFreeNormalSpriteSlot_LowPriority();
      if (k == 0xff || !OwSpawnEnemy(kBoo, col * 16, row * 16)) return;  // Again when a slot is free.
      spr_property_bits167a[k] |= 4;  // They wait outside the picture, too.
      g_ow.ghost[k] = 1 + (i << 2) + ghost;
    }
  }
}

bool OwHauntSpeaks(const OwNpc *a) {
  const OwHaunts *all = &g_ow.towns.haunts;
  for (int i = 0; i < kHauntMax; i++)
    if (all->rec[i].state == kHauntHaunted && all->rec[i].left == g_ow.town.left && abs(all->rec[i].x - g_ow.town.left - a->door / 16) <= kOwHousePitch + 4) return true;
  return false;
}

// ---- The picture. Reads the state, changes nothing.

int OwHauntsSeen(int wx, const OwHaunt *seen[kHauntSeen]) {
  int n = 0;
  for (int i = 0; i < kHauntMax && n < kHauntSeen; i++)
    if (g_ow.towns.haunts.rec[i].state == kHauntHaunted && abs(g_ow.towns.haunts.rec[i].x - wx) < 64) seen[n++] = &g_ow.towns.haunts.rec[i];
  return n;
}

#define RGB(r, g, b) (uint16_t)(0x8000 | (r) | (g) << 5 | (b) << 10)

// Threads from a corner, r away from it, and rings between them.
static bool Web(int u, int v) {
  int r = u + v;
  if (u < 0 || v < 0 || r > 26) return false;
  return u == 0 || v == 0 || u == v || (r < 22 && (u == 2 * v || v == 2 * u)) || ((r == 9 || r == 16 || r == 23) && (u + 2 * v) % 5);
}

// A plank nailed across a door, two rows high: falling and rising. 0: nothing.
static uint16_t Boards(int u, int v) {
  int fall = v - 5 - u / 4, rise = v - 22 + u / 3;
  for (int i = 0; i < 2; i++) {
    int d = i ? rise : fall;
    if (d < 0 || d > 5) continue;
    if ((u == 2 || u == 13) && (d == 2 || d == 3)) return RGB(20, 20, 22);
    return d == 0 ? RGB(17, 14, 12) : d == 5 ? RGB(4, 3, 4) : (u + 3 * d) % 7 == 0 ? RGB(8, 6, 6) : RGB(12, 9, 8);
  }
  return 0;
}

// A small blue flame that hovers, for a cell.
static uint16_t Flame(int u, int v, uint32_t clock) {
  static const char *const art[2][10] = {
    {"...#....", "...##...", "..#o#...", "..#oo#..", ".#ooo#..", ".#owoo#.", ".#owwo#.", ".#owwo#.", "..#oo#..", "...##..."},
    {"....#...", "...#....", "...##...", "..#oo#..", "..#ooo#.", ".#oowo#.", ".#owwo#.", ".#owwo#.", "..#oo#..", "...##..."}};
  int y = v - 2 - ((clock >> 5 & 3) == 3 ? 1 : clock >> 5 & 3 ? (clock >> 5 & 3) - 1 : 0), x = u - 4;
  if (x < 0 || x > 7 || y < 0 || y > 9) return 0;
  char c = art[clock >> 3 & 1][y][x];
  return c == '#' ? RGB(6, 12, 28) : c == 'o' ? RGB(12, 22, 31) : c == 'w' ? RGB(27, 31, 31) : 0;
}

void OwHauntRun(const OwHaunt *h, int wx, int wy, int n, bool door, bool torch, uint32_t clock, uint16_t *colors) {
  int left = (h->x + h->west) * 16, right = (h->x + h->east + 1) * 16, top = (h->y + h->up) * 16, bottom = (h->y + h->down + 1) * 16;
  bool night = OwIsNight(clock);
  for (int i = 0; i < n; i++) {
    int x = wx + i, r = colors[i] & 31, g = colors[i] >> 5 & 31, b = colors[i] >> 10 & 31;
    bool inside = x >= left && x < right && wy >= top && wy < bottom;
    if (colors[i]) {
      if (torch && (r > b + 6 || r + g > 44)) {  // The fire: blue at night, out by day.
        colors[i] = night ? RGB(b / 2 + 4, g * 3 / 4 + 4, IntMin(31, r + 4)) : RGB(6, 6, 7);
      } else {  // The color has gone out of it.
        int gray = (r + 2 * g + b) / 4, edge = inside ? 5 : 6;
        colors[i] = RGB((r + 2 * gray) / 3 * edge / 8, (g + 3 * gray) / 4 * edge / 8 + 1, IntMin(31, (b + 3 * gray) / 4 * edge / 8 + 3));
        // Cracks and missing chips in what is around the room.
        int crack = (x * 5 + (wy >> 1) * 7 + (wy >> 3) * 11) & 63;
        if (!inside && !door && ((x + (wy >> 2) * 3 + (wy & 3)) % 37 == 0 || crack == 0)) colors[i] = RGB(2, 2, 4);
      }
    }
    uint16_t over = 0;
    if (door) {
      over = Boards(x & 15, wy - bottom + 32);
    } else if (inside) {
      if (Web(x - left, wy - top) || Web(right - 1 - x, wy - top)) over = RGB(17, 18, 21);
      if (night && x >> 4 == OwHauntLightX(h) && wy >> 4 == OwHauntLightY(h) && !torch) {
        uint16_t flame = Flame(x & 15, wy & 15, clock);
        if (flame) over = flame;
      }
    }
    if (over) colors[i] = over;
  }
}
