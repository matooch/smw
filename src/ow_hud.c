// Open-world hotbar HUD (ticket 016). Not part of the ROM-free unit tests: it uses the menu's font and g_ow.
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_tint.h"
#include "ow_landmark.h"
#include "ow_hud.h"
#include "ow_emote.h"
#include "ow_edit.h"
#include "ow_enemy.h"
#include "ow_cam.h"
#include "ow_aim.h"
#include "ow_people.h"
#include "ow_arena.h"
#include "ow_folk_game.h"
#include "ow_fort_game.h"
#include "ow_fort_draw.h"
#include "ow_craft.h"
#include "ow_clock.h"
#include "ow_hp.h"
#include "ow_inv.h"
#include "ow_input.h"
#include "config.h"
#include "ow_house.h"
#include "ow_trade.h"
#include "ow_egg.h"
#include "ow_items.h"
#include "ow_console.h"
#include "ow_tally.h"
#include "ow_lesson.h"
#include "ow_rng.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_use.h"
#include "ow_jobs_game.h"
#include "ow_plan_game.h"
#include "ow_yoshi_game.h"
#include "ow_zones.h"
#include "ow_ending.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "smw_rtl.h"
#include "variables.h"

#include "assets/art/items.inc"
uint16_t OwItemIconColor(int item, int x, int y) {
  uint32_t c = kIconColors[kItemIcons[item][y][x]];
  return c ? 0x8000 | (c >> 19 & 31) | (c >> 11 & 31) << 5 | (c >> 3 & 31) << 10 : 0;
}

#include "ui_canvas.h"

enum { kCell = 16 };
static void Banner(const Canvas *c, int y, const char *text, uint32_t color);
static void QuestNews(const Canvas *c, int player, bool ready);
static const char *QuestName(const OwQuestEntry *e);
// Only P1 publishes pointer targets, even if a different zone draws last.
OwPane g_ow_online_crop;
static OwPane pane_crop, mouse_crop;
static int g_hud_width = 256;

static void HudPosition(int width, int sx, int sy, int *x, int *y) {
  OwPane crop = g_ow_online_crop.w ? g_ow_online_crop : pane_crop;
  if (!crop.w) {
    OwScreenToCanvas(width, SmwLocalCoopZoomQ8(), sx, sy, x, y);
    return;
  }
  *x = OwPaneEdge(sx, crop.x, crop.w, width) - (width - 256) / 2;
  *y = OwPaneEdge(sy, crop.y, crop.h, 224);
}

void OwHudToScreen(int x, int y, int *sx, int *sy) {
  if (g_ow_online_crop.w) OwPaneToScreen(g_ow_online_crop, g_hud_width, x, y, sx, sy);
  else if (mouse_crop.w) OwPaneToScreen(mouse_crop, g_hud_width, x, y, sx, sy);
  else OwCanvasToScreen(g_hud_width, SmwLocalCoopZoomQ8(), x, y, sx, sy);
}

static Canvas WorldCanvas(uint8_t *pixels, int pitch, int width, int scale) {
  OwPane crop = g_ow_online_crop.w ? g_ow_online_crop : pane_crop;
  return (Canvas){pixels, pitch, scale, (width - 256) / 2, width, crop.w ? 0 : SmwLocalCoopZoomQ8(), crop};
}

static void Text(const Canvas *c, int x, int y, const char *text, uint32_t color) {
  UiText(c, x, y, text, INT32_MAX, 1, color);
}

static int Measure(const char *s) { return *s ? 6 * (int)strlen(s) - 1 : 0; }

// Rebuilt per displayed frame. Reserve the world before placing fixed-size labels.
// Four avatar bounds and at most ten target rectangles per seat are
// unconditional. Additional labels can only enter via Claim.
static OwHudRect menu_badge, occupied[96], buttons[3], kit_hits[256];
static int hud_local, mouse_player;
static bool compact;
static int used, fixed;  // From `fixed` on: what a claim must avoid.
static OwBelt mouse_belt;

static bool Claim(OwHudRect r) {
  for (int i = fixed; i < used; i++)
    if (OwHudOverlap(occupied[i], r)) return false;
  if (used >= countof(occupied)) return false;
  occupied[used++] = r;
  return true;
}

static bool Label(const Canvas *c, int x, int y, const char *s, uint32_t color) {
  int w = Measure(s) + 10;
  if (y < 0 || y > 211 || x < -c->offset || x + w > 256 + c->offset ||
      !Claim((OwHudRect){x, y, w, 13})) return false;
  Plate(c, x, y, w, 13, false);
  Text(c, x + 5, y + 3, s, color);
  return true;
}

static uint32_t DimColor(uint32_t col);
static void Emote(const Canvas *c, int x, int y, int emote);

// Original silver chevron, shared between the icon and the spinning projectile.
static void Boomerang(const Canvas *c, int x, int y, int phase) {
  const OwItemDef *item = OwItem(kOwItemBoomerang);
  for (int i = 0; i < 12; i++)
    for (int j = 0; j < 11; j++) {
      int d = j - abs(i - 6);
      if (d < 0 || d > 4)
        continue;
      uint32_t color = d == 0 || d == 4 || !i || i == 11 ? item->edge :
                       i == 3 || i == 8 ? 0xffed9020 : item->body;
      int u = phase & 1 ? 11 - j : i, v = phase & 1 ? i : j;
      Fill(c, x + (phase & 2 ? 11 - u : u), y + (phase & 2 ? 11 - v : v),
           1, 1, color);
    }
}

// Read the stock extended hammer's SP3 tile directly from the live OBJ bank.
static void Hammer(const Canvas *c, int x, int y, int phase) {
  for (int j = 0; j < 16; j++)
    for (int i = 0; i < 16; i++) {
      int tile = 8 + (i >> 3) + (j >> 3) * 16;
      const uint16 *row = &g_ppu->vram[(PPU_objTileAdr2(g_ppu) + tile * 16 + (j & 7)) & 0x7fff];
      int shift = 7 - (i & 7);
      int index = ((row[0] >> shift) & 1) | ((row[0] >> (shift + 7)) & 2) |
                  (((row[8] >> shift) & 1) << 2) | (((row[8] >> (shift + 8)) & 1) << 3);
      if (!index)
        continue;
      uint32_t rgb = g_ppu->cgram[0xb0 + index];
      int u = phase & 1 ? 15 - j : i, v = phase & 1 ? i : j;
      Fill(c, x + (phase & 2 ? 15 - u : u), y + (phase & 2 ? 15 - v : v), 1, 1,
           0xff000000 | ((rgb & 31) << 19) | ((rgb & 992) << 6) | ((rgb & 31744) >> 7));
    }
}

// Original 12x12 bomb icon. The fuse and highlights blink faster near detonation.
static void BombArt(const Canvas *c, int x, int y, bool flash, bool frost) {
  static const char art[][13] = {
    "........ss.s", "......ff.ss.", ".....f..s.s.", "...#####....",
    "..#+++++#...", ".#+**++++#..", "#+*+++++++#.", "#+++++++++#.",
    "#+++++++++#.", ".#+++++++#..", "..#+++++#...", "...#####....",
  };
  for (int j = 0; j < 12; j++)
    for (int i = 0; i < 12; i++) {
      char v = art[j][i];
      if (v == '.') continue;
      uint32_t color = v == '#' ? OwItem(kOwItemBomb)->edge : v == '*' ? 0xffffffff :
          v == 's' ? 0xffffce30 : v == 'f' ? 0xffb26424 : frost ? flash ? 0xffe8ffff : 0xff58b8f0 : flash ? 0xffff4832 : OwItem(kOwItemBomb)->body;
      Fill(c, x + i, y + j, 1, 1, color);
    }
}

static uint32_t Argb(uint16_t c) { return 0xff000000 | (c & 31) << 19 | (c & 992) << 6 | (c & 31744) >> 7; }

// Ticket 084d. A cap blinks in its last second and a half.
static void DrawCaps(const Canvas *c) {
  for (int p = 0; p < kOwPlayers; p++) {
    const OwCap *cap = &g_ow.caps[p];
    uint32_t left = cap->until - g_ow.clock;
    if (!OwWorldOn() || cap->until <= g_ow.clock || (left < 90 && left & 8) || abs(cap->x - g_ow.window_x0) > 1024) continue;
    int x = (cap->x - g_ow.window_x0) * 16 - 8 - (int16)mirror_current_layer1_xpos;
    int y = (cap->y - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    for (int j = 0; j < 16; j++)
      for (int i = 0; i < 32; i++) {
        uint16_t v = OwCapPixel(i, j, true, 0);
        if (v) Fill(c, x + i, y + j, 1, 1, Argb(v));
      }
  }
}

// The cloud bridges of ticket 086d blink the same way.
static void DrawJars(const Canvas *c) {
  for (int p = 0; p < kOwPlayers; p++) {
    const OwJar *jar = &g_ow.jars[p];
    uint32_t left = jar->until - g_ow.clock;
    if (!OwWorldOn() || jar->until <= g_ow.clock || (left < 90 && left & 8) || abs(jar->x - g_ow.window_x0) > 1024) continue;
    int x = (jar->x - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos;
    int y = (jar->y - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    for (int j = 0; j < 16; j++)
      for (int i = 0; i < jar->n * 16; i++) {
        uint16_t v = OwBridgePixel(i, j, jar->n);
        if (v) Fill(c, x + i, y + j, 1, 1, Argb(v));
      }
  }
}

// The Boos of a ring (ticket 087a) go through walls, so they are in front of all.
static void DrawRings(const Canvas *c) {
  for (int i = 0; OwWorldOn() && i < kFortUses; i++) {
    const OwFortUse *u = &g_ow.forts.use[i];
    if (!u->fort) continue;
    const OwFortDef *d = OwFortDefAt(u->fort - 1);
    const OwFortSite *s = OwFortSiteAt(g_ow.seed, u->fort - 1);
    const OwFortRoom *r = &d->room[u->room - 1];
    if (abs(s->x - g_ow.window_x0) > 1024) continue;
    for (int k = r->first; k < r->first + r->count; k++)
      for (int n = 0, x, y; d->parts[k].kind == kFortRing && n < kFortRingSize; n++) {
        if (!OwFortRingBoo(&g_ow.forts, u->fort - 1, u->room, &d->parts[k], n, &x, &y)) continue;
        bool left = y > (d->parts[k].y + 1) * 16;  // They look where they go.
        x += (s->x - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos - 8;
        y += (s->y - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y) - 8;
        for (int j = 0; j < 256; j++) {
          uint16_t v = OwBooPixel(j & 15, j >> 4, left);
          if (v) Fill(c, x + (j & 15), y + (j >> 4), 1, 1, Argb(v));
        }
      }
  }
}

// A ghost lamp shows what lies buried around its wearer: a glint on chests and coin blocks under the ground.
static void DrawBuried(const Canvas *c) {
  int left = (int16)mirror_current_layer1_xpos, top = (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  uint32_t color = g_ow.clock & 16 ? Gold : 0xffa8f0ff;
  for (int slot = 0; OwWorldOn() && slot < (g_simultaneous_coop ? OwZoneSlots() : 1); slot++) {
    if (!OwWears(&g_ow.inv[slot], kOwItemGhostLamp)) continue;
    int px = ((int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8) >> 4, py = ((int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 20) >> 4;
    for (int y = py - kOwLampRadius; y <= py + kOwLampRadius; y++)
      for (int x = px - kOwLampRadius; x <= px + kOwLampRadius; x++) {
        if (!OwGhostLight(x * 16 + 8, y * 16 + 8) || g_ow.window_y0 + y <= OwSurface2(g_ow.seed, g_ow.window_x0 + x)) continue;
        int tile = OwTileAt(g_ow.window_x0 + x, y);
        for (int i = 0; (tile == kOwChest || tile == kMatCoinBlock) && i < 4; i++) {  // Four corners.
          int cx = x * 16 - left + (i & 1 ? 12 : 0), cy = y * 16 - top + (i & 2 ? 15 : 0);
          Fill(c, cx, cy, 4, 1, color);
          Fill(c, x * 16 - left + (i & 1 ? 15 : 0), y * 16 - top + (i & 2 ? 12 : 0), 1, 4, color);
        }
      }
  }
}

static void DrawIceBalls(const Canvas *c) {
  static const char art[][9] = {"..####..", ".#oooo#.", "#oOOooo#", "#oO.Ooo#", "#ooOooo#", "#oooooo#", ".#oooo#.", "..####.."};
  for (int k = 0; k < 10; k++) {
    if (ext_spr_spriteid[k] != 5 || !OwIceBall(k)) continue;
    int x = (int16)(ext_spr_xpos_lo[k] | ext_spr_xpos_hi[k] << 8) - (int16)mirror_current_layer1_xpos;
    int y = (int16)(ext_spr_ypos_lo[k] | ext_spr_ypos_hi[k] << 8) - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    for (int j = 0; j < 8; j++)
      for (int i = 0; i < 8; i++)
        if (art[j][i] != '.' || i > 1 && i < 6 && j == 3) Fill(c, x + i, y + j, 1, 1, art[j][i] == '#' ? 0xff2868b0 : art[j][i] == 'o' ? 0xff78d0f8 : 0xffffffff);
  }
}

static void DrawBombs(const Canvas *c) {
  for (int p = 0; p < (g_simultaneous_coop ? OwZoneSlots() : 1); p++)
    for (int i = 0; i < kBombSlots; i++) {
      const OwBomb *b = &g_ow.bombs[p].lit[i];
      if (b->fuse <= 1) continue;
      int x = (b->x - g_ow.window_x0) * 16 + 2 - (int16)mirror_current_layer1_xpos;
      int y = (b->y - g_ow.window_y0) * 16 + 2 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
      BombArt(c, x, y, (b->fuse / (b->fuse > 60 ? 12 : 4)) & 1, b->frost);
    }
}

// Ticket 086a: a Sumo Bro's lightning and flames. Their stock tiles are not among those the world keeps loaded.
static void DrawSumoFire(const Canvas *c) {
  static const char *const bolt[] = {"....#####.", "...#+++#..", "..#+*+#...", ".#+*+###..", "#+**+++#..", "####+*+#..",
                                     "...#*+#...", "..#*+#....", ".#*+#.....", ".#+#......", "#+#.......", "##........"};
  int left = (int16)mirror_current_layer1_xpos, top = (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  for (int k = 0; k < 12; k++) {
    if (spr_current_status[k] < 8 || spr_spriteid[k] != 0x2b || spr_decrementing_table1540[k])
      continue;
    int x = (int16)PAIR16(spr_xpos_hi[k], spr_xpos_lo[k]) - left, y = (int16)PAIR16(spr_ypos_hi[k], spr_ypos_lo[k]) - top;
    for (int j = 0; j < 12; j++)
      for (int i = 0; i < 10; i++)
        if (bolt[j][i] != '.')
          Fill(c, x + 3 + (g_ow.clock & 4 ? 9 - i : i), y + 2 + j, 1, 1, bolt[j][i] == '#' ? 0xffb05000 : bolt[j][i] == '+' ? 0xffffd020 : 0xffffffe0);
  }
  for (int k = 0; k < 10; k++) {
    int left_over = cluster_spr_table0f4a[k];
    if (cluster_spr_spriteid[k] != 6 || !left_over)
      continue;
    int x = (int16)PAIR16(cluster_spr_xpos_hi[k], cluster_spr_xpos_lo[k]) - left;
    int foot = (int16)PAIR16(cluster_spr_ypos_hi[k], cluster_spr_ypos_lo[k]) - top + 32;
    int tall = IntMin(IntMin(left_over / 2, 64 - left_over / 2) + 6, 30);  // Grows, burns and dies down.
    for (int j = 0; j < tall; j++)
      for (int i = 0; i < 16; i++) {
        int sway = (OwHash3(90, j >> 2, g_ow.clock / 4 + k) & 3) * j / tall;
        int half = (tall - j) * 8 / tall + (j < 5 ? 0 : 1), d = abs(i - 8 - sway + 1);
        if (d <= half)
          Fill(c, x + i, foot - 1 - j, 1, 1, d * 3 < half && j < tall / 2 ? 0xfffff8c0 : d * 3 < half * 2 ? 0xffffc020 : d < half ? 0xfff07010 : 0xffa82008);
      }
  }
}

static void KeyIcon(const Canvas *c, int x, int y) {
  static const char art[][13] = {".####.......", "#++++#######", "#+..+++++++#", "#++++#+#+###", ".####.#.#..."};
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 12; i++)
      if (art[j][i] != '.')
        Fill(c, x + i, y + j, 1, 1, art[j][i] == '#' ? 0xff5a3000 : 0xffffd020);
}

// Ticket 082: the stronghold key floats over whoever carries it. It is not an item, so no slot shows it.
static void DrawFortKey(const Canvas *c, int p) {
  if (!g_ow.forts.key[OwZonePlayer(p)]) return;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) - (int16)mirror_current_layer1_xpos + 2;
  int y = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) - (int16)mirror_current_layer1_ypos + (g_ow.clock / 16 & 1);
  if (!*SmwPlayerCtxByte(p, &player_current_power_up)) y += 8;
  KeyIcon(c, x, y - 4);
  int left = OwFortKeyLeft(&g_ow.forts, g_ow.forts.key[OwZonePlayer(p)] - 1);
  if (left > 0) {  // Ticket 087c: how much of its half minute is left.
    int wide = IntMin(14, left * 14 / 1800 + 1);
    Fill(c, x - 2, y - 9, 16, 4, 0xff000000);
    if (left > 300 || g_ow.clock & 8)
      Fill(c, x - 1, y - 8, wide, 2, left > 600 ? 0xff40d850 : 0xffff5020);
  }
}

static void DrawThrows(const Canvas *c, int p) {
  const OwThrows *t = &g_ow.throws[p];
  int left = (int16)mirror_current_layer1_xpos, top = (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  if (t->stone.dir) {
    int x = (int32_t)(t->stone.x - (uint32_t)g_ow.window_x0 * 16) - left, y = t->stone.y - g_ow.window_y0 * 16 - top;
    Fill(c, x - 2, y - 3, 4, 6, Ink), Fill(c, x - 3, y - 2, 6, 4, Ink);
    Fill(c, x - 2, y - 2, 4, 4, OwItem(kMatGravel)->body), Fill(c, x - 1, y - 2, 2, 1, 0xffffffff);
  }
  for (int i = 0; i < 2; i++) {
    const OwFlight *f = i ? &t->boomerang : &t->hammer;
    if (!f->dir)
      continue;
    int x = (int32_t)(f->x - (uint32_t)g_ow.window_x0 * 16) - (int16)mirror_current_layer1_xpos;
    int y = f->y - g_ow.window_y0 * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    int phase = (g_ow.clock / 4) & 3;
    if (i)
      Boomerang(c, x - 6, y - 6, phase);
    else
      Hammer(c, x - 8, y - 8, phase);
  }
}

static void SizedIcon(const Canvas *c, int x, int y, int item, int size, bool dim) {
  if (!item || item > kOwItemIdMax) return;
  for (int j = 0; j < size; j++)
    for (int i = 0; i < size; i++) {
      uint32_t color = kIconColors[kItemIcons[item][(16 * j + 8) / size][(16 * i + 8) / size]];
      if (color) Fill(c, x + i, y + j, 1, 1, dim ? DimColor(color) : color);
    }
}

static void Icon(const Canvas *c, int x, int y, int item, bool dim) {
  SizedIcon(c, x, y, item, 16, dim);
}

// Rotate around the grip at (3,12). Inverse sampling keeps the blade solid
// between poses. Cosine and sine are in units of 1/256. t runs from 0 to 1.
static void HeldTool(const Canvas *c, int item, int x, int y, int dir, float t) {
  float left = 1 - t, angle = -0.87f + 2.14f * (1 - left * left * left);  // Whips down from -50 degrees and settles at 73.
  int a = (int)(256 * cosf(angle)), b = (int)(256 * sinf(angle));
  for (int dy = -18; dy <= 18; dy++)
    for (int dx = -14; dx <= 18; dx++) {
      int u = 3 * 256 + 128 + a * dx + b * dy;
      int v = 12 * 256 + 128 - b * dx + a * dy;
      if ((unsigned)u >= 16 * 256 || (unsigned)v >= 16 * 256) continue;
      uint32_t color = kIconColors[kItemIcons[item][v / 256][u / 256]];
      if (color)
        Fill(c, x + dir * dx, y + dy, 1, 1, color);
    }
}

// Two HP per heart. Leave a hollow outline for missing HP.
static void Hearts(const Canvas *c, int x, int y, int hp, int count) {
  static const int inset[] = {1, 0, 0, 0, 1, 2, 3};
  for (int i = 0; i < count; i++, x += 9) {
    for (int j = 0; j < 7; j++) {
      int a = inset[j];
      Fill(c, x + a, y + j, 7 - 2 * a, 1, Fog);
      if (j && j < 6) Fill(c, x + a + 1, y + j, 5 - 2 * a, 1, Plum);
      if (hp > i * 2)
        Fill(c, x + a, y + j, (hp == i * 2 + 1 ? 4 : 7 - a) - a, 1, 0xffff666b);
    }
    Fill(c, x + 3, y, 1, 1, Plum);
    if (hp > i * 2) Fill(c, x + 1, y + 1, 2, 1, Milk);
  }
}

void OwPaneDraw(uint8_t *pixels, int pitch, int slot, int width, OwPane crop) {
  int player = OwZonePlayer(slot);
  pane_crop = crop;
  OwHudDraw(pixels, pitch, width, 1, slot, 1, player);
  OwInvUiDraw(pixels, pitch, width, 1, slot);
  OwMapDraw(pixels, pitch, width, 1, player, g_simultaneous_players);
  if (OwInputWaiting(player)) {
    Canvas c = {pixels, pitch, 1, (width - 256) / 2};
    char text[40];
    snprintf(text, sizeof(text), "P%d WAITING FOR CONTROLLER", player + 1);
    Plate(&c, 48, 101, 160, 22, false);
    Text(&c, 56, 109, text, Gold);
  }
  pane_crop = (OwPane){0};
}

static void DayIcon(const Canvas *c, int x, int y) {
  if (OwIsNight(g_ow.clock)) {
    const uint32_t col = 0xffdcdcf0;  // Pale moon: a crescent open to the right.
    Fill(c, x + 3, y, 4, 1, col);
    Fill(c, x + 2, y + 1, 2, 1, col);
    Fill(c, x + 1, y + 2, 2, 4, col);
    Fill(c, x + 2, y + 6, 2, 1, col);
    Fill(c, x + 3, y + 7, 4, 1, col);
    return;
  }
  const uint32_t col = 0xffffd800;  // Sun: a yellow core with rays.
  Fill(c, x + 2, y + 2, 4, 4, col);
  Fill(c, x + 3, y, 2, 1, col), Fill(c, x + 3, y + 7, 2, 1, col);
  Fill(c, x, y + 3, 1, 2, col), Fill(c, x + 7, y + 3, 1, 2, col);
  Fill(c, x + 1, y + 1, 1, 1, col), Fill(c, x + 6, y + 1, 1, 1, col);
  Fill(c, x + 1, y + 6, 1, 1, col), Fill(c, x + 6, y + 6, 1, 1, col);
}

static void CoinIcon(const Canvas *c, int x, int y) {
  Fill(c, x + 1, y, 4, 8, 0xffdb8400);
  Fill(c, x, y + 1, 6, 6, 0xffffce31);
  Fill(c, x + 1, y + 2, 1, 4, 0xfffff2a0);
  Fill(c, x + 3, y + 2, 1, 4, 0xffbc6300);
}

static const char *const kNpcNames[32] = {
    "PIP",    "MOSS",   "TANSY",  "BRAM",   "OLIVE",  "RUFUS",  "FERN",   "SAGE",
    "DAISY",  "CLOVER", "ROBIN",  "WREN",   "HAZEL",  "MAPLE",  "BIRCH",  "CEDAR",
    "POPPY",  "LUPIN",  "ASTER",  "IRIS",   "BASIL",  "THYME",  "SPROUT", "NETTLE",
    "ROSE",   "LILY",   "VINE",   "OAK",    "ELM",    "ASH",    "WILLOW", "BRIAR",
};

static const char *const kNpcRoleWords[kNpcRoles] = {"TRADER", "SMITH", "GUIDE", "INNKEEPER"};

// The same rectangles drive paint and the next mouse sample. Only the
// keyboard/mouse seat publishes hit targets.
// The button to press, by its name on the player's controller, and what it does.
static const char *Prompt(char out[16], int player, int button, const char *key, const char *action) {
  bool pad = OwPromptOnPad(player);
  snprintf(out, 16, "%s%s%s", pad ? OwPadName(player, button) : key, pad || *key ? " " : "", action);
  return out;
}

static int KitButton(const Canvas *c, int player, int id, OwHudRect r, const char *label, bool active) {
  bool mouse = player == mouse_player;
  if (mouse) kit_hits[id] = r;
  bool over = mouse && OwInputHover() == id;
  Fill(c, r.x, r.y, r.w, r.h, over ? Gold : Ink);
  Text(c, r.x + (r.w - Measure(label)) / 2, r.y + (r.h - 7) / 2, label, over ? Ink : active ? Gold : Mint);
  if (active) Fill(c, r.x, r.y + r.h - 2, r.w, 2, Gold);
  return r.x + r.w + 2;
}

static void DialogueBox(const Canvas *c, int slot, int player, OwHudRect b, bool bed) {
  const OwTown *town = &g_ow.town;
  const OwNpc *npc = OwTownFind(town, g_ow.dialogue.player[player].npc);
  if (!bed && !npc) return;
  bool small = b.w == 128;
  int x = b.x + 6, y = b.y + 7;
  char text[96] = {0};
  int line = g_ow.dialogue.player[player].line;
  if (bed) {
    Text(c, x + 17, y, "BED", Gold);
    snprintf(text, sizeof(text), "Spawn point saved\nSleep until %s?", OwIsNight(g_ow.clock) ? "dawn" : "night");
  } else {
    char title[32];
    snprintf(title, sizeof(title), small ? "%s/%s" : "%s / %s", kNpcNames[npc->who % 32], kNpcRoleWords[npc->role % kNpcRoles]);
    Text(c, x + 17, y, title, Gold);
    int points = OwFolkPoints(&g_ow.folks, town->left, npc->home, player);
    Hearts(c, small ? x : x + 184, small ? y + 12 : y, points / 10, 5);
    if (OwHostile(&g_ow.folks, player, town->left))
      Text(c, small ? x + 52 : x + 134, small ? y + 12 : y, "HOSTILE", Rose);
    OwPersona who = npc->persona;
    int lost = OwFolkFriend(g_ow.seed, town->left, npc->home, town->count);
    char place[24];
    OwVillageName(g_ow.seed, town->left, place);
    const OwTalk *talk = &g_ow.dialogue.player[player];
    int fort = 0;
    int number = line == kOwFortLine ? talk->cursor : 0;
    static const char *const planned[kOwKeyCount + 1] = {[5] = "Haunted manor", "Old fortress", "Magma citadel"};
    if (number) {
      while (fort < OwFortCount() && OwFortDefAt(fort)->number != number) fort++;
      if (fort == OwFortCount() || !OwFortHoused(fort)) line = kOwUnbuiltLine, fort = 0;
    }
    const OwFortSite *site = OwFortSiteAt(g_ow.seed, fort);
    int way = site->stump - (town->left + npc->x / 16), egg_x, egg_y;
    bool egg = line == kOwEggLine && OwEggChest(g_ow.seed, &egg_x, &egg_y);
    if (egg) way = egg_x - (town->left + npc->x / 16);
    int to = line == kOwInviteLine ? OwFolkInviteTo(player, npc) : -1;
    if (to >= 0) OwVillageName(g_ow.seed, g_ow.towns.site[to].x - kTownReach, place);
    char needs[32] = "";
    const OwJob *job = OwJobOf(&g_ow.jobs, town->left, npc->home);
    if (line == kOwHouseLine) snprintf(needs, sizeof(needs), "%s", OwHouseNeeds(talk->cursor));
    if (line == kOwStopLine) OwJobStopText(needs, sizeof(needs), job ? job : &(OwJob){0});
    for (char *c = needs; *c; c++) *c = tolower((unsigned char)*c);
    char wish[32] = "";
    const OwQuestEntry *e = OwQuestFind(&g_ow.quests, player, town->left, npc->home);
    if (e) {
      OwQuest q = OwQuestOf(g_ow.seed, e);
      if (line == kOwProgressLine) OwQuestShort(q, OwQuestHave(q, &g_ow.story, &g_ow.inv[slot], e, player), wish, sizeof(wish));
      else OwQuestText(q, wish, sizeof(wish));
      if (line == kOwGiveLine) memmove(wish, strchr(wish, ' ') + 1, strlen(strchr(wish, ' ')));  // "BRING 10 WOOD" without the verb.
    }
    OwTalkFill(text, sizeof(text), OwTalkText(line), &(OwTalkWords){
      place, kNpcNames[town->actors[lost < 0 ? 0 : lost].who % 32], needs[0] ? needs : OwItem(who.likes)->name, OwItem(who.dislikes)->name,
      line == kOwFortLine || egg ? IntMax((abs(way) + 25) / 50 * 50, 50)
                          : OwFine(&g_ow.folks, player, town->left, __builtin_popcount(g_ow.story.keys[player])),
      line == kOwUnbuiltLine ? planned[number] : OwFortName(OwFortDefAt(fort)->number), way < 0 ? "left" : "right",
      egg ? egg_y < 160 ? "not very deep" : "down deep" : site->y < site->ground ? "in the sky" : site->top < 230 ? "near the top" : site->top < 340 ? "halfway down" : "very deep", wish});
  }
  y += small ? 24 : 18;
  Fill(c, x, y - 5, b.w - 12, 1, Rim);
  // Preserve the authored two lines. In a corner wrap each at a word.
  for (char *p = text; *p; y += 11) {
    int len = strcspn(p, "\n");
    if (small && len > 19) {
      len = 19;
      while (len && p[len] != ' ') len--;
      if (!len) len = 19;
    }
    char end = p[len];
    p[len] = 0;
    Text(c, x, y, p, Milk);
    p[len] = end;
    p += len + (end == ' ' || end == '\n');
  }
}

// A slot's icon with its count at the bottom right, drawn at (x, y) inside a kCell square.
static void StackCount(const Canvas *c, int x, int y, int count) {
  // Three-bit rows, top to bottom. Keep the top eight rows of art clear.
  static const uint8_t digits[10][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7}, {7,5,7,1,7},
  };
  int w = count >= 10 ? 9 : 5;
  Fill(c, x + kCell - w - 1, y + 8, w, 7, 0xff10141c);
  for (int right = x + kCell - 3; count; count /= 10, right -= 4)
    for (int row = 0; row < 5; row++)
      for (int col = 0; col < 3; col++)
        if (digits[count % 10][row] & (1 << col))
          Fill(c, right - col, y + 9 + row, 1, 1, 0xffffffff);
}

static void Stack(const Canvas *c, int x, int y, int item, int count) {
  Icon(c, x, y, item, false);
  if (count > 1) StackCount(c, x, y, count);
}

// Only the mouse seat publishes row hits, in the same table as the pack.
static void PeopleRow(const Canvas *c, int player, OwHudRect r, int cell, bool focus,
                      int item, const char *name, const char *value) {
  if (player == mouse_player) kit_hits[cell] = r;
  Fill(c, r.x, r.y, r.w, r.h, focus ? Gold : Ink);
  int x = r.x + 9, y = r.y + 4;
  if (focus) Text(c, r.x + 2, y, ">", Ink);
  if (item == kChestCoins) CoinIcon(c, x + 3, y);
  else if (item) Icon(c, x, r.y, item, false);
  if (item) x += 17;
  if (name) Text(c, x, y, name, focus ? Ink : Milk);
  if (value) Text(c, r.x + r.w - 3 - Measure(value), y, value, focus ? Ink : Mint);
}

static void ChestBox(const Canvas *c, int player, const OwInv *v, OwHudRect b) {
  const OwChestMenu *m = &g_ow.chests.menu[player];
  const OwChest *box = &g_ow.chests.table.entries[m->index - 1];
  bool small = b.w == 128;
  int hover = player == mouse_player ? OwInputHover() : 0;
  int focus = hover && hover <= kChestSlots + kOwSlots ? hover - 1 : m->row + m->side * kChestSlots;
  bool pad = OwPromptOnPad(player);
  char text[48];
  for (int side = 0; side < 2; side++) {
    int n = side ? kOwSlots : kChestSlots;
    const uint8_t *items = side ? v->item : box->item, *counts = side ? v->count : box->count;
    int first = side * kChestSlots;
    OwHudRect start = OwChestCell(b, first);
    int top = start.y - (small ? 10 : 13);
    Text(c, start.x + (small && !side ? 6 : 0), top, side ? "PACK" : "CHEST", (focus >= kChestSlots) == side ? Gold : Milk);
    int used = 0;
    for (int i = 0; i < n; i++) {
      int index = first + i, id = items[i];
      OwHudRect r = OwChestCell(b, index);
      if (player == mouse_player) kit_hits[index + 1] = r;
      Plate(c, r.x, r.y, r.w, r.h, index == focus);
      if (side && i == OwHandSlot(v)) Fill(c, r.x + 2, r.y + r.h - 2, r.w - 4, 1, Gold);
      if (index == focus) {
        const char *name = !id ? "EMPTY" : id == kChestCoins ? "COINS" : OwItem(id)->name;
        if (id) snprintf(text, sizeof(text), "%s X%d", name, counts[i]);
        else snprintf(text, sizeof(text), "%s", name);
        Text(c, b.x + (small ? 5 : 20), b.y + (small ? 85 : 170), text, Gold);
      }
      if (!id) continue;
      used++;
      int size = small ? 7 : 16;
      if (id == kChestCoins) CoinIcon(c, r.x + (r.w - 6) / 2, r.y + (r.h - 8) / 2);
      else SizedIcon(c, r.x + (r.w - size) / 2, r.y, id, size, false);
      if (!small && counts[i] > 1) StackCount(c, r.x + r.w - 16, r.y + r.h - 16, counts[i]);
    }
    snprintf(text, sizeof(text), "%d/%d", used, n);
    Text(c, b.x + b.w - (small ? 16 : 20) - Measure(text), top, text, Fog);
  }
  int y = b.y + (small ? 95 : 185), h = small ? 13 : 17;
  if (!small) {
    char label[16];
    KitButton(c, player, kPackMove, (OwHudRect){b.x + 6, y, 72, h},
              Prompt(label, player, kGamepadBtn_B, "SPACE", m->side ? "STORE" : "TAKE"), false);
    snprintf(text, sizeof(text), "%s STACK ALL SIMILAR", pad ? OwPadName(player, kGamepadBtn_X) : "SHIFT");
  }
  KitButton(c, player, kPackStackSimilar, (OwHudRect){b.x + (small ? 4 : 80), y, small ? 105 : 142, h},
            small ? "STACK ALL SIMILAR" : text, false);
  KitButton(c, player, kPackClose, (OwHudRect){b.x + (small ? 111 : 224), y, small ? 13 : 18, h}, "X", false);
}

static void TradeBox(const Canvas *c, int slot, int player, OwHudRect b, const char **action) {
  const OwTalk *t = &g_ow.dialogue.player[player];
  const OwInv *v = &g_ow.inv[slot];
  bool smith = t->line == kOwUpgrade, sell = t->line == kOwSell, small = b.w == 128;
  int x = b.x + 6, y = b.y + 4, rows = small ? 1 : 6;
  uint32_t coins = g_ow.coins[slot];
  char text[48];
  if (smith) Text(c, x + 17, y + 3, "SMITH", Gold);
  else {
    KitButton(c, player, kPackTab, (OwHudRect){x + 17, y, 44, 14}, "BUY", !sell);
    KitButton(c, player, kPackTab + 1, (OwHudRect){x + 64, y, 44, 14}, "SELL", sell);
  }
  snprintf(text, sizeof(text), "WALLET %u", coins);
  Text(c, x + (small ? 0 : 125), small ? b.y + 41 : y + 3, text, Milk);
  if (OwRaidClosed(&g_ow.raids, g_ow.town.left, g_ow.clock)) {
    Text(c, x, b.y + 25, "CLOSED", Rose);
    return;
  }
  OwUpgrade tools[kOwSlots];
  OwOffers o = {0};
  int goods = OwFolkGoods(player, OwTownFind(&g_ow.town, t->npc));
  if (!smith) o = OwTradeOffers(g_ow.seed, t->npc, v, g_ow.story.beaten, goods);
  int n = smith ? OwUpgrades(v, tools) : sell ? o.sells : o.buys;
  int cursor = OwListMove(t->cursor, 0, n), first = OwPeopleStart(cursor, rows);
  if (!n) {
    Text(c, x, b.y + 25, smith ? "NO TOOLS" : "EMPTY", Fog);
    return;
  }
  for (int i = first; i < n && i < first + rows; i++) {
    int item = smith ? v->item[tools[i].slot] : sell ? v->item[o.slots[i]] : o.stock[i];
    snprintf(text, sizeof(text), "%d", sell ? v->count[o.slots[i]] : 1);
    PeopleRow(c, player, OwPeopleRow(b, 0, i - first, small), i + 1, i == cursor, item,
              OwItem(item)->name, text);
  }
  if (small && !smith) {
    snprintf(text, sizeof(text), "%d/%d", cursor + 1, n);
    Text(c, x + 116 - Measure(text), b.y + 52, text, Fog);
  }
  if (!small) {
    Fill(c, x + 120, b.y + 21, 116, 106, Ink);
    snprintf(text, sizeof(text), "%d/%d", cursor + 1, n);
    Text(c, x, b.y + 138, text, Fog);
    if (smith) snprintf(text, sizeof(text), "TOOL SLOT %d", tools[cursor].slot + 1);
    else snprintf(text, sizeof(text), "LEFT BUY   RIGHT SELL");
    Text(c, x, b.y + 155, text, Mint);
    x += 125;
  }
  y = b.y + (small ? 52 : 28);
  int step = small ? 10 : 18;
  const char *reason = NULL;
  if (smith) {
    OwUpgrade u = tools[cursor];
    int bars = OwInvCount(v, u.bar);
    snprintf(text, sizeof(text), "> %s", OwItem(u.result)->name);
    Text(c, x, y, text, Gold);
    snprintf(text, sizeof(text), "%s %d/%d", OwItem(u.bar)->name, bars, kOwUpgradeBars);
    Text(c, x, y + step, text, bars < kOwUpgradeBars ? Rose : Milk);
    snprintf(text, sizeof(text), "COST %d COINS", u.price);
    Text(c, x, y + 2 * step, text, coins < u.price ? Rose : Milk);
    reason = OwUpgradeRefusal(v, coins, u, goods);
    *action = "UPGRADE";
  } else {
    OwMarket market = {&g_ow.dialogue, g_ow.clock / kOwDayFrames, g_ow.town.left, player, g_ow.story.beaten};
    int purse = OwPurseLeft(market, t->npc);
    const OwNpc *npc = OwTownFind(&g_ow.town, t->npc);
    int item = sell ? v->item[o.slots[cursor]] : o.stock[cursor];
    int price = OwPrice(item, sell, npc ? OwTrustDiscount(goods, OwLevelDiscount(OwFolkLevel(player, npc))) : 0);
    *action = sell ? "SELL ONE" : "BUY ONE";
    Text(c, x, y, *action, Gold);
    snprintf(text, sizeof(text), "%s %d COINS", sell ? "GET" : "PAY", price);
    Text(c, x, y + step, text, Milk);
    snprintf(text, sizeof(text), "PURSE %d", purse);
    Text(c, x, y + 2 * step, text, Mint);
    OwInv copy = *v;
    if (sell && price > purse) reason = "PURSE LOW";
    else if (sell && coins > UINT32_MAX - price) reason = "WALLET FULL";
    else if (!sell && coins < price) reason = "NEED COINS";
    else if (!sell && !OwInvAdd(&copy, item)) reason = "PACK FULL";
  }
  if (reason) {
    Text(c, x, y + 3 * step, reason, Rose);
    *action = NULL;
  }
}

static void WellBox(const Canvas *c, int player, OwHudRect b) {
  const OwWellMenu *m = &g_ow.well_menu[player];
  bool small = b.w == 128;
  int rows = small ? 3 : kWellRows, list[kWellRows];
  int first = OwPeopleStart(m->cursor, rows);
  int n = OwWellList(m->origin, first, list, rows);
  Text(c, b.x + 23, b.y + 7, "STAR WELLS", Gold);
  if (!n) Text(c, b.x + 6, b.y + 25, "NO WELLS AWAKE", Fog);
  for (int i = 0; i < n; i++) {
    int left, x = list[i], delta = first + i - m->cursor;
    bool town = OwVillageSite(g_ow.seed, x, &left) != 0;
    char name[kOwVillageNameSize], distance[32];
    OwVillageName(g_ow.seed, town ? left : x, name);
    snprintf(distance, sizeof(distance), "%d COL %s", abs(x - m->origin), x < m->origin ? "WEST" : "EAST");
    PeopleRow(c, player, OwPeopleRow(b, 0, i, true), kWellClick + delta, !delta, 0, name, small ? NULL : distance);
    if (!delta && small) Text(c, b.x + 6, b.y + 78, distance, Mint);
  }
}

static void PipeBox(const Canvas *c, int player, OwHudRect b) {
  const OwWellMenu *m = &g_ow.well_menu[player];
  bool small = b.w == 128;
  int rows = small ? 3 : kWellRows, first = OwPeopleStart(m->cursor, rows), n = (int)g_ow.wells.pipes - 1;
  char text[40];
  Text(c, b.x + 23, b.y + 7, "PIPES", Gold);
  if (n < 1) {
    Text(c, b.x + 6, b.y + 25, small ? "BUILD ANOTHER PIPE" : "BUILD ANOTHER PIPE TO TRAVEL TO", Fog);
    return;
  }
  snprintf(text, sizeof(text), "%d/%d", m->cursor + 1, n);
  Text(c, b.x + b.w - 6 - Measure(text), b.y + 7, text, Mint);
  for (int i = first; i < first + rows && i < n; i++) {
    const OwPipe *to = &g_ow.wells.pipe[OwPipeNth(m, i)];
    bool open = OwPipeOpen(to, 2), focus = i == m->cursor;
    int left, dx = to->x - m->origin, dy = to->y - m->origin_y;
    char name[kOwVillageNameSize];
    OwVillageName(g_ow.seed, OwVillageSite(g_ow.seed, to->x, &left) && abs(to->y - OwSurface2(g_ow.seed, to->x)) < 16 ? left : to->x + to->y * 7919, name);
    int at = snprintf(text, sizeof(text), "%d %s", abs(dx), dx < 0 ? "WEST" : "EAST");
    if (dy) snprintf(text + at, sizeof(text) - at, " %d %s", abs(dy), dy < 0 ? "UP" : "DOWN");
    if (!open) strcpy(text, "BLOCKED");
    OwHudRect r = OwPeopleRow(b, 0, i - first, true);
    PeopleRow(c, player, r, kWellClick + i - m->cursor, focus, 0, name, small ? NULL : text);
    if (!small && !open && !focus) Text(c, r.x + r.w - 3 - Measure(text), r.y + 4, text, Rose);
    if (small && focus) Text(c, b.x + 6, b.y + 78, text, open ? Mint : Rose);
  }
}

// What the banner knows. Only a picture, looked up twice a second.
static void BannerBox(const Canvas *c, int player, OwHudRect b) {
  static struct { OwTownBed beds[kTownHomes + kTownBeds]; int8_t home[kTownHomes + kTownBeds]; const char *who[kTownHomes + kTownBeds]; int n, x; uint32_t at; } seen;
  const OwWellMenu *m = &g_ow.well_menu[player];
  int i = OwTownAt(&g_ow.towns, m->origin);
  bool small = b.w == 128;
  int rows = small ? 3 : kWellRows, pitch = 18, people = 0;
  if (i < 0) return;
  if (seen.x != m->origin || g_ow.clock - seen.at >= 30) {
    seen.x = m->origin, seen.at = g_ow.clock;
    seen.n = 0;
    for (int h = 0; h < kTownHomes; h++) {  // Who lives here, also in what is left of a house.
      const OwResident *r = &g_ow.towns.site[i].home[h];
      if (r->state != kHomeLived) continue;
      OwRoom room;
      OwPersona who;
      const OwFolk *f = OwFolkFind(&g_ow.folks, m->origin - kTownReach, h);
      seen.who[seen.n] = OwHauntAt(&g_ow.towns.haunts, r->bed_x, r->bed_y, 0) ? "HAUNTED" : f && f->died ? "EMPTY" : kNpcNames[OwWhoLives(&g_ow.towns, g_ow.seed, m->origin - kTownReach, h, 0, 0, &who) % 32];
      seen.home[seen.n] = f && f->died ? -1 : h;
      seen.beds[seen.n++] = (OwTownBed){r->bed_x, r->bed_y, OwHouseCheck(&g_ow.edits, g_ow.seed, r->bed_x, r->bed_y, &room)};
    }
    OwTownBed beds[kTownBeds];
    for (int k = 0, lived = seen.n, n = OwTownHouses(&g_ow.edits, g_ow.seed, &g_ow.towns.site[i], beds); k < n; k++) {
      bool known = false;
      for (int j = 0; j < lived; j++) known |= seen.beds[j].x == beds[k].x && seen.beds[j].y == beds[k].y;
      if (known) continue;
      seen.who[seen.n] = OwHauntAt(&g_ow.towns.haunts, beds[k].x, beds[k].y, 0) ? "HAUNTED" : beds[k].needs ? NULL : OwPlayersHouse(&g_ow.edits, g_ow.seed, &g_ow.beds, beds[k].x, beds[k].y) ? "YOUR HOUSE" : "READY";
      seen.home[seen.n] = -1;
      seen.beds[seen.n++] = beds[k];
    }
  }
  char name[kOwVillageNameSize], text[48];
  OwVillageName(g_ow.seed, m->origin - kTownReach, name);
  for (char *p = name; *p; p++) *p = toupper((unsigned char)*p);
  Text(c, b.x + 23, b.y + 7, name, Gold);
  for (int h = 0; h < kTownHomes; h++) people += g_ow.towns.site[i].home[h].state == kHomeLived;
  snprintf(text, sizeof(text), small ? "L%d" : "%d OF %d LIVE HERE  LEVEL %d", small ? g_ow.towns.site[i].level : people, kTownHomes, g_ow.towns.site[i].level);
  Text(c, b.x + b.w - 6 - Measure(text), b.y + 7, text, Mint);
  if (!seen.n) {
    static const char *const how[] = {"NO HOUSE HERE YET. A HOUSE HAS", "WALLS, A ROOF AND A FLOOR,", "BACK WALLS EVERYWHERE INSIDE,", "A DOOR, A LIGHT AND A BED."};
    for (int k = 0; k < (small ? 1 : 4); k++) Text(c, b.x + 6, b.y + 25 + 12 * k, small ? "NO HOUSE HERE YET" : how[k], Fog);
    return;
  }
  int first = IntMax(0, IntMin(m->cursor, seen.n - rows));
  for (int k = first; k < first + rows && k < seen.n; k++) {
    int dx = seen.beds[k].x - m->origin, needs = seen.beds[k].needs, y = b.y + 25 + (k - first) * pitch;
    snprintf(text, sizeof(text), "%d %s", abs(dx), dx < 0 ? small ? "W" : "WEST" : small ? "E" : "EAST");
    Text(c, b.x + 6, y, text, Milk);
    const char *who = seen.who[k];
    if (needs) snprintf(text, sizeof(text), "%s%s%s", small ? "" : who ? who : "NEEDS", small ? "" : who ? ": " : " ", OwHouseNeeds(needs));
    else snprintf(text, sizeof(text), "%s", who);
    if (!needs && seen.home[k] >= 0) {  // Their work, and under it what stops it.
      const OwJob *j = OwJobOf(&g_ow.jobs, m->origin - kTownReach, seen.home[k]);
      char stop[32] = "";
      if (j && j->stop) OwJobStopText(stop, sizeof(stop), j);
      if (!small) snprintf(text, sizeof(text), "%s: %s", who, OwJobName(j ? j->job : 0));
      else if (!*stop) snprintf(stop, sizeof(stop), "%s", OwJobName(j ? j->job : 0));
      Text(c, b.x + (small ? 6 : 66), y + 8, small && !strncmp(stop, "NEEDS ", 6) ? stop + 6 : stop, j && j->stop ? Rose : Fog);
    }
    Text(c, b.x + (small ? 34 : 66), y, text, needs == kHouseGood && strcmp(who, "HAUNTED") ? Mint : Rose);
  }
}

// See-through: every other pixel of what is still to come. Red: no room there.
static void DrawPlan(const Canvas *c, const OwPlan *plan, int x, int y, int slot) {
  int zoom = 2 + c->zoom_q8 / 128;
  for (int i = 0; i < plan->w * plan->h; i++) {
    int wx = x + i % plan->w, wy = y + i / plan->w, sx = (wx - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos;
    int sy = (wy - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    if (sx < -200 || sx > 440 || sy < -120 || sy > 330 || (!plan->cell[i] && !plan->wall[i])) continue;
    bool blocked = slot >= 0 && !OwPlanSpot(slot, plan, i, wx, wy);
    int state = OwPlanCell(plan, i, &g_ow.edits, g_ow.seed, wx, wy), item = OwPlanNext(plan, i, &g_ow.edits, g_ow.seed, wx, wy);
    if (state == kCellDone) continue;
    if (plan->cell[i] != kPlanClear && plan->cell[i]) item = plan->cell[i];
    for (int j = 0; j < 16; j++)
      for (int k = j % zoom; k < 16; k += zoom) {
        uint32_t color = blocked || state == kCellBlocked ? 0xffff4040 : item ? kIconColors[kItemIcons[item][j][k]] : 0;
        if (color) Fill(c, sx + k, sy + j, 1, 1, color);
      }
    if (state == kCellDig && !blocked)  // To be dug out first.
      for (int k = 2; k < 14; k += 2) Fill(c, sx + k, sy + k, 1, 1, Gold), Fill(c, sx + 15 - k, sy + k, 1, 1, Gold);
  }
}

// Ticket 238: a home somebody is still to move into: unlit at night, and a board at the door.
static void DrawToLet(const Canvas *c) {
  const OwSettle *s = &g_ow.settle;
  const OwTown *town = &g_ow.town;
  if (g_ow.arena || !s->here || !town->count || town->left != s->left) return;
  OwVillage v = OwVillageAt(g_ow.seed, s->left);
  for (int i = 0; i < town->count && i < v.count; i++) {
    bool claimed = false;
    for (int p = 0; p < kOwPlayers; p++) claimed |= g_ow.claims.house[p] == i + 1 && g_ow.claims.left[p] == s->left;
    if (s->here >> i & 1 || claimed) continue;
    const OwHouse *h = &v.houses[i];
    int y = (v.floor - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    int x = (h->left - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos;
    if (OwIsNight(g_ow.clock)) {
      int wx = x + (h->right - h->left) * 8 + 1;
      Fill(c, wx, y - 44, 14, 14, 0xff624731);
      Fill(c, wx + 2, y - 42, 10, 10, 0xff10141c);
      Fill(c, wx + 6, y - 42, 2, 10, 0xff624731);
      Fill(c, wx + 2, y - 38, 10, 2, 0xff624731);
    }
    x -= 16;  // Outside the door.
    Fill(c, x + 7, y - 8, 2, 8, 0xff624731);
    Fill(c, x, y - 18, 16, 11, 0xff10141c);
    Fill(c, x + 1, y - 17, 14, 9, 0xffc39164);
    for (int k = 0; k < 10; k += 3) Fill(c, x + 3 + k, y - 15, 2, 2, 0xff624731);  // "TO LET", too small to read.
    for (int k = 0; k < 8; k += 3) Fill(c, x + 4 + k, y - 12, 2, 2, 0xff624731);
  }
}

// Twice: under the HUD, and what goes into it.
static void DrawPlans(const Canvas *world, const Canvas *hud, int first, int count, int local) {
  if (g_ow.arena) return;
  for (int i = 0; world && i < kSiteMax; i++)
    if (g_ow.plans.site[i].plan.w) DrawPlan(world, &g_ow.plans.site[i].plan, g_ow.plans.site[i].x, g_ow.plans.site[i].y, -1);
  for (int p = first; p < first + count && p < kOwPlayers; p++) {
    int player = OwZonePlayer(p), x, y, tx, ty;
    const OwPlanHand *h = &g_ow.plans.hand[player];
    const OwPlan *plan;
    char text[40];
    if (!h->mode || (local >= 0 && player != local) || g_ow.well_menu[player].open) continue;
    if (OwPlanHeld(p, &plan, &x, &y)) {
      if (world) DrawPlan(world, plan, x, y, p);
      snprintf(text, sizeof(text), "PLACE %s", OwPlanName(plan));
      if (hud) Banner(hud, 30, text, Milk);
      continue;
    }
    OwPlayerTarget(p, &tx, &ty);
    x = g_ow.window_x0 + tx, y = g_ow.window_y0 + ty;
    int left = h->mode == kHandSecond ? IntMin(x, h->x) : x, top = h->mode == kHandSecond ? IntMin(y, h->y) : y;
    int w = h->mode == kHandSecond ? abs(x - h->x) + 1 : 1, tall = h->mode == kHandSecond ? abs(y - h->y) + 1 : 1;
    bool big = w > kPlanW || tall > kPlanH;
    int sx = (left - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos, sy = (top - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    for (int k = 0; world && k < 4; k++)
      Fill(world, sx + (k == 1 ? w * 16 - 1 : 0), sy + (k == 3 ? tall * 16 - 1 : 0), k < 2 ? 1 : w * 16, k < 2 ? tall * 16 : 1, big ? 0xffff4040 : Gold);
    if (h->mode == kHandFirst) snprintf(text, sizeof(text), "MARK ONE CORNER");
    else snprintf(text, sizeof(text), "%s %d X %d", big ? "TOO BIG:" : "MARK THE OTHER:", w, tall);
    if (hud) Banner(hud, 30, text, big ? Rose : Milk);
  }
}

static void PlanBox(const Canvas *c, int player, OwHudRect b, const char **action) {
  const OwWellMenu *m = &g_ow.well_menu[player];
  bool small = b.w == 128;
  int rows = small ? 3 : 8, count = OwPlanRows(m->target), first = OwPeopleStart(m->cursor, rows), y = b.y + (small ? 78 : 171);
  const char *title[] = {"BLUEPRINTS", OwPlanName(OwPlanOf(player, m->origin % kPlanSlots)), "ITS NAME", "SITE"};
  char text[48];
  *action = "CHOOSE";
  if (m->target == kPageSite) {
    const OwSite *s = &g_ow.plans.site[m->origin];
    uint16_t need[256] = {0};
    int left = OwSiteLeft(s, &g_ow.edits, g_ow.seed, need), at = 0, most = small ? 5 : 16;
    snprintf(text, sizeof(text), small ? "%s: %d" : "%s: %d TO GO", OwPlanName(&s->plan), left);
    Text(c, b.x + 23, b.y + 7, text, Gold);
    for (int id = 1; id < 256; id++) {
      if (!need[id] || at >= most) continue;
      snprintf(text, sizeof(text), "%d %s", need[id], id == kPlanClear ? "TO DIG OUT" : OwItem(id)->name);
      Text(c, b.x + 6 + (small ? 0 : at / 8 * 118), b.y + 25 + (small ? at : at % 8) * (small ? 12 : 17), text, Milk);
      at++;
    }
    *action = small ? "CANCEL" : "CANCEL SITE";
    return;
  }
  Text(c, b.x + 23, b.y + 7, title[m->target], Gold);
  for (int i = first; i < first + rows && i < count; i++) {
    const OwPlan *plan = m->target == kPagePlans ? OwPlanOf(player, i) : NULL;
    const char *name = plan ? plan->w ? OwPlanName(plan) : "EMPTY" : m->target == kPageName ? OwPlanNameOf(i) : i ? "MARK ANEW" : "PLACE";
    if (plan && plan->w) snprintf(text, sizeof(text), "%d X %d", plan->w, plan->h);
    PeopleRow(c, player, OwPeopleRow(b, 0, i - first, true), 1 + i, i == m->cursor, 0, name, plan && plan->w ? text : NULL);
  }
  if (small) snprintf(text, sizeof(text), "%d/%d", m->cursor + 1, count);
  else snprintf(text, sizeof(text), "%s", m->target == kPageName ? "WHAT IS IT CALLED?" : m->target == kPageSlot ? m->cursor ? "MARK TWO CORNERS OF SOMETHING ELSE" : "CHOOSE WHERE IT GOES" :
                m->cursor < kPlanSlots && !OwPlanOf(player, m->cursor)->w ? "MARK TWO CORNERS OF A BUILDING" : m->cursor < kPlanSlots ? "ONE OF YOURS" : "READY TO BUILD");
  Text(c, b.x + 6, y, text, Mint);
}

// What a crafter makes: the second page of the box below.
static void MakeBox(const Canvas *c, int player, OwHudRect b, const char **action) {
  const OwWellMenu *m = &g_ow.well_menu[player];
  const OwJob *j = OwJobOf(&g_ow.jobs, m->origin, m->origin_y);
  bool small = b.w == 128;
  int rows = small ? 3 : 8, count = 0, n = 0;
  while (OwJobRecipe(count)) count++;
  int first = OwPeopleStart(m->cursor, rows);
  char text[64] = "";
  Text(c, b.x + 23, b.y + 7, "WHAT TO MAKE", Gold);
  for (int i = first; i < first + rows && i < count; i++) {
    const OwRecipe *r = OwJobRecipe(i);
    PeopleRow(c, player, OwPeopleRow(b, 0, i - first, true), 1 + i, i == m->cursor, r->out, OwItem(r->out)->name, j && j->job == kJobCraft && j->make == r->out ? "NOW" : NULL);
  }
  const OwRecipe *r = OwJobRecipe(m->cursor);
  for (int k = 0; r && k < 3 && r->in[k]; k++) n += snprintf(text + n, sizeof(text) - n, "%s%d %s", k ? ", " : "", r->in_count[k], OwItem(r->in[k])->name);
  if (small) snprintf(text, sizeof(text), "%d/%d", m->cursor + 1, count);
  Text(c, b.x + 6, b.y + (small ? 78 : 171), text, Mint);
  *action = "CHOOSE";
}

static void JobBox(const Canvas *c, int player, OwHudRect b, const char **action) {
  static const char *const does[] = {"TAKES LIFE AS IT COMES", "BRINGS WOOD, STONE AND MORE EACH DAY", "TENDS EVERY PLOT NEAR THE CHEST", "MAKES ONE THING FROM THE CHEST", "WALKS THE TOWN AT NIGHT AND FIGHTS", "BUILDS BLUEPRINTS FROM THE CHEST"};
  static const char *const friend[] = {"", "MET", "FRIEND", "CLOSE FRIEND", "BEST FRIEND", "TOO TIMID"};
  const OwWellMenu *m = &g_ow.well_menu[player];
  const OwJob *j = OwJobOf(&g_ow.jobs, m->origin, m->origin_y);
  bool small = b.w == 128;
  int rows = small ? 3 : 8, first = OwPeopleStart(m->cursor, rows), needs;
  char text[48];
  if (m->origin_y >= g_ow.town.count) return;
  if (m->target) {
    MakeBox(c, player, b, action);
    return;
  }
  snprintf(text, sizeof(text), "WORK FOR %s", kNpcNames[g_ow.town.actors[m->origin_y].who % 32]);
  Text(c, b.x + 23, b.y + 7, text, Gold);
  for (int i = first; i < first + rows && i < kJobRows; i++) {
    int job = OwJobRow(player, i, &needs);
    const char *value = needs ? friend[needs] : job >= 0 && job == (j ? j->job : 0) ? j && job == kJobCraft ? OwItem(j->make)->name : "NOW" : NULL;
    if (job < 0 && j && j->linked) snprintf(text, sizeof(text), "%d %s", abs(j->chest_x - m->origin - kTownReach), j->chest_x < m->origin + kTownReach ? "WEST" : "EAST"), value = text;
    if (job < 0 && !value) value = j ? "NONE" : NULL;
    OwHudRect r = OwPeopleRow(b, 0, i - first, true);
    PeopleRow(c, player, r, 1 + i, i == m->cursor, 0, job < 0 ? "CHEST" : OwJobName(job), needs ? NULL : value);
    if (needs) Text(c, r.x + r.w - 3 - Measure(value), r.y + 4, value, i == m->cursor ? Ink : Rose);
  }
  int job = OwJobRow(player, m->cursor, &needs);
  *action = needs || (job < 0 && !j) ? NULL : job < 0 ? "NEXT CHEST" : "CHOOSE";
  if (small && !needs) *action = job < 0 ? "NEXT" : "CHOOSE";
  int y = b.y + (small ? 78 : 171);
  if (j && j->stop) OwJobStopText(text, sizeof(text), j);
  else snprintf(text, sizeof(text), "%s", needs == kTooTimid ? "THEY WOULD ONLY RUN AWAY" : needs ? "THEY DON'T KNOW YOU WELL ENOUGH" : job < 0 ? "WHERE THEIR THINGS COME AND GO" : does[job]);
  if (small && !(j && j->stop)) snprintf(text, sizeof(text), "%d/%d", m->cursor + 1, kJobRows);
  Text(c, b.x + 6, y, text, j && j->stop ? Rose : Mint);
}

static void PeoplePanel(const Canvas *c, int slot, int player, OwHudRect b) {
  bool well = g_ow.well_menu[player].open, chest = g_ow.chests.menu[player].index;
  bool bed = g_ow.acts[slot].bed_question, small = b.w == 128;
  int line = g_ow.dialogue.player[player].line;
  if (!well && !chest && !line && !bed) return;
  if (!small && !well && !chest && !OwShopOpen(line)) b.y = 104, b.h = 86;
  Plate(c, b.x, b.y, b.w, b.h, false);
  char seat[] = {'P', '1' + player, 0};
  Text(c, b.x + (chest ? 4 : 6), b.y + (chest && small ? 3 : 7), seat, Mint);
  const char *action = NULL;
  if (well) {
    int kind = g_ow.well_menu[player].pipe;
    if (kind == kMenuJobs) JobBox(c, player, b, &action);
    else if (kind == kMenuPlan) PlanBox(c, player, b, &action);
    else {
      (kind == 3 ? BannerBox : kind ? PipeBox : WellBox)(c, player, b);
      action = kind == 3 || (kind && g_ow.wells.pipes < 2) ? NULL : "TRAVEL";
    }
  } else if (chest) {
    ChestBox(c, player, &g_ow.inv[slot], b);
    return;
  } else if (OwShopOpen(line)) {
    TradeBox(c, slot, player, b, &action);
  } else {
    DialogueBox(c, slot, player, b, bed);
    action = bed ? "SLEEP" : line == kOwGiveLine ? "GIVE" : line == kOwLiveLine ? "CLAIM" : line == kOwFineLine ? "PAY" :
             line == kOwInviteLine ? "INVITE" : line == kOwJobLine ? "GIVE WORK" : line == kOwTradeLine ? "TRADE" : line == kOwUpgradeLine ? "SMITH" : "NEXT";
  }
  bool pad = OwPromptOnPad(player);
  int y = b.y + b.h - 19, x = b.x + 6;
  Fill(c, x, y - 2, b.w - 12, 1, Rim);
  if (action) {
    char text[24];
    snprintf(text, sizeof(text), "%s%s%s", pad ? OwPadName(player, kGamepadBtn_B) : small ? "" : "SPACE", pad || !small ? " " : "", action);
    KitButton(c, player, kPackMove, (OwHudRect){x, y, small ? 63 : 120, 15}, text, false);
  }
  int w = small ? 48 : 80;
  char close[16];
  KitButton(c, player, kPackClose, (OwHudRect){b.x + b.w - w - 6, y, w, 15}, Prompt(close, player, kGamepadBtn_A, "E", !small && !well && !chest && (line == kOwInviteLine || line == kOwJobLine || line == kOwGiveLine) ? "NOT NOW" : "CLOSE"), false);
}

// Original stone ring and floating star, drawn in world pixels. Only the pool
// and the front lip overlap a small player standing inside the ring.
static void DrawWells(const Canvas *c) {
  static const char *const ring[] = {
    "....########....",
    "..##hhh##hhh##..",
    ".#hhsss##ssshh#.",
    "#hs#~~~~~~~~#sh#",
    "#s#~~******~~#s#",
    "#s#~***++***~#s#",
    "#dh#~~~~~~~~#hd#",
    "#sshh######hhss#",
    "#ds#hh####hh#sd#",
    ".#d#ss#**#ss#d#.",
    ".#ssdd#**#ddss#.",
    "..#ddd####ddd#..",
    "...##########...",
  };
  static const char *const star[] = {
    ".....#.....",
    "....#*#....",
    "....#*#....",
    "...#*+*#...",
    ".##**+**##.",
    "#**+++++**#",
    ".##**+**##.",
    "...#*+*#...",
    "....#*#....",
    "....#*#....",
    ".....#.....",
  };
  if (!OwWorldOn()) return;
  int camera = (int16)mirror_current_layer1_xpos;
  int center = g_ow.window_x0 + ((camera + (c->crop.w ? c->crop.x + c->crop.w / 2 : 128)) >> 4);
  int radius = c->width / 32 + 2 + c->zoom_q8 / 4096;
  for (int col = center - radius; col <= center + radius; col++) {
    if (!OwWellHere(col)) continue;
    int x = (col - g_ow.window_x0) * 16 - camera;
    int y = (OwSurface2(g_ow.seed, col) - g_ow.window_y0) * 16 -
            (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    bool lit = OwWellAwake(&g_ow.wells, col) || OwVillageWell(g_ow.seed, col) == col;
    int sy = y - 32 + (lit && (g_ow.clock & 32));
    if (lit && OwIsNight(g_ow.clock)) {
      for (int j = -11; j <= 11; j++)
        for (int i = -11; i <= 11; i++) {
          int d = i * i + j * j;
          if (d < 122 && (d < 64 || ((i + j) & 1)))
            Fill(c, x + 8 + i, sy + 5 + j, 1, 1, d < 42 ? 0xff5fe1ff : 0xff3861bc);
        }
    }
    for (int part = 0; part < 2; part++) {
      for (int j = 0; j < (part ? 11 : 13); j++) {
        const char *row = part ? star[j] : ring[j];
        for (int i = 0; row[i]; i++) {
          char ch = row[i];
          if (ch == '.') continue;
          uint32_t color = ch == '#' ? 0xff201c39 : ch == 'd' ? 0xff464568 :
                           ch == 's' ? 0xff8182a2 : ch == 'h' ? 0xffdbdcef :
                           ch == '~' ? (lit ? 0xff1673cf : 0xff2e3453) :
                           ch == '+' ? (lit ? 0xfffffff1 : 0xff9caac4) :
                           !lit ? 0xff55638b : part ? 0xffffcb35 : 0xff55faff;
          Fill(c, x + i + (part ? 3 : 0), (part ? sy : y - 13) + j, 1, 1, color);
        }
      }
    }
  }
}

// Recorded exploration extents use the logical picture width regardless
// of how many pixels the renderer gives P1's HUD.
int OwHudWidth(void) {
  return mouse_crop.w && g_simultaneous_players < 4 ? g_hud_width / 2 : g_hud_width;
}
int OwHudCell(int x, int y) { return OwPackHit(kit_hits, x, y); }

static void Centered(const Canvas *c, int middle, int y, const char *text, uint32_t color) {
  int x = middle - (int)strlen(text) * 3;
  Text(c, x + 1, y + 1, text, 0xff10141c);
  Text(c, x, y, text, color);
}

// One or two rows of text on a dark plate at the top, in nobody's way.
static void Banner(const Canvas *c, int y, const char *text, uint32_t color) {
  char row[2][40] = {"", ""};
  sscanf(text, "%39[^\n]\n%39[^\n]", row[0], row[1]);
  int w = IntMax(Measure(row[0]), Measure(row[1])) + 10, h = row[1][0] ? 24 : 13;
  for (; y + h <= 190; y += 3) {
    if (!Claim((OwHudRect){128 - w / 2, y, w, h})) continue;
    Plate(c, 128 - w / 2, y, w, h, false);
    for (int i = 0; i < 2; i++) Centered(c, 128, y + 3 + 11 * i, row[i], color);
    break;
  }
}

// Ticket 084: the countdown at the gate, the name when the fight starts, and the HP bar with a mark at each phase.
static void RoofHud(const Canvas *c, const OwBoss *b);

// The light that comes up through the open roof, over the picture and under the words. From the first of these frames the fight's bar is gone.
static void EndingLight(const Canvas *c, int t) {
  for (int y = 0; y < 224 * c->scale; y++) {
    int up = 224 - y / c->scale, in = t * 2 - up - (y / c->scale & 3) * 2, heat = IntMin(in * 2, 40 + t);
    uint32_t *out = (uint32_t *)(c->pixels + y * c->pitch);
    for (int x = 0; heat > 0 && x < (256 + 2 * c->offset) * c->scale; x++) {
      uint32_t was = out[x], now = 0;
      static const uint8_t kLight[3] = {0x60, 0xb8, 0xff};
      for (int i = 0; i < 3; i++) {
        int v = was >> 8 * i & 255;
        now |= (uint32_t)(v + (kLight[i] - v) * heat / 256) << 8 * i;
      }
      out[x] = now | 0xff000000;
    }
  }
}

// The five pictures, over everything.
static void EndingPictures(const Canvas *c, int player) {
  const OwBoss *b = g_ow.arena ? &g_ow.bosses[g_ow.arena - 1] : NULL;
  int t = b ? OwBossEnding(b) - 1 - kEndLight : -1;
  if (t < 0) return;
  int n = IntMin(t / kEndPicture, kEndPictures - 1), at = t - n * kEndPicture, dim = IntMin(16, IntMax(0, IntMin(at, kEndPicture - 1 - at)));
  for (int y = 0; y < 224; y++)
    for (int x = -c->offset; x < 256 + c->offset; x++) {
      uint32_t p = OwEndingPixel(n, x, y);
      Fill(c, x, y, 1, 1, 0xff000000 | (p >> 16 & 255) * dim / 16 << 16 | (p >> 8 & 255) * dim / 16 << 8 | (p & 255) * dim / 16);
    }
  char text[40];
  snprintf(text, sizeof(text), "HOLD %s TO SKIP", OwPromptOnPad(player) ? OwPadName(player, kGamepadBtn_B) : "SPACE");
  Plate(c, 248 - Measure(text), 207, Measure(text) + 8, 13, false);
  Text(c, 252 - Measure(text), 210, text, b->quit[player] ? Gold : Fog);
}

static void BossHud(const Canvas *c, const OwBoss *b) {
  int ending = b ? OwBossEnding(b) : 0;
  if (ending) {
    EndingLight(c, ending);
    if (ending < kEndLight) Banner(c, 30, kOwBossDefs[b->kind].after, 0xffffffff);
    return;
  }
  if (b && b->kind == kOwBossBowser && b->state == kBossWipe) RoofHud(c, b);
  if (!b || b->state == kBossWipe) return;
  const char *name = kOwBossDefs[b->kind].name;
  char text[48];
  if (b->state == kBossCountdown) {
    snprintf(text, sizeof(text), b->kind == kOwBossLarry ? "THE LOCKS TURN: %d" : "GATE CLOSES IN %d", (kBossCountdownFrames - b->timer + 59) / 60);
    Banner(c, b->kind == kOwBossLarry ? 150 : 34, text, Gold);  // Under the floor: his gate is something to look at.
    return;
  }
  // One row, name and bar: it hides as little of the boss as it can.
  enum { kLeft = 34, kSpan = 188 };
  int falls = kOwBossDefs[b->kind].falls, top = 19;
  int left = kLeft + Measure(name) + 10, w = kLeft + kSpan - 5 - 8 * falls - left;
  while (top < 100 && !Claim((OwHudRect){kLeft, top, kSpan, 14})) top += 3;
  Plate(c, kLeft, top, kSpan, 14, false);
  Text(c, kLeft + 5, top + 4, name, Gold);
  int fill = (b->hp * w + b->hp_max - 1) / b->hp_max, y = top + 4;
  Fill(c, left, y, w, 6, 0xff4a2430);
  if (fill) Fill(c, left, y, fill, 6, b->flash ? 0xffffffff : Rose);
  if (fill) Fill(c, left, y, fill, 1, 0xffff98a0);
  bool ticks = b->kind == kOwBossBowser || (OwBossOpenRoom(b) && !OwBossSide(b));
  for (int i = 1; i < 3 && !falls && !ticks; i++) Fill(c, left + w * i / 3, y, 1, 6, 0xffffffff);
  for (int i = 1; i < b->hp_max && ticks; i++) Fill(c, left + w * i / b->hp_max, y + 4, 1, 2, 0xffffffff);  // Their bars count throws, and Reznors.
  for (int i = 0; i < falls; i++)  // One lamp for each time he must still go over.
    Fill(c, left + w + 4 + i * 8, y, 4, 6, i < falls - b->phase - (b->state == kBossBeaten) ? Gold : 0xff4a2430);
  if (b->kind == kOwBossBowser) RoofHud(c, b);  // Under the bar.
  if (b->kind == kOwBossBowser && b->state == kBossBeaten && b->timer < 300) return;  // Not while the car still comes apart.
  if (b->state == kBossBeaten || (!b->attacks && (b->state == kBossIntro ? b->timer >= kBossNameFrames : b->state == kBossWalk)))
    Banner(c, 30, b->state == kBossBeaten ? kOwBossDefs[b->kind].after : kOwBossDefs[b->kind].before, 0xffffffff);
}

// The clock when a last light saved the player, as this picture has seen it; one from before the world was loaded does not count.
static struct { uint32_t day, clock; bool known; } light_seen[kOwPlayers];
static uint32_t LightSaved(int player) {
  uint32_t day = g_ow.story.light_day[player];
  if (light_seen[player].known && day > light_seen[player].day) light_seen[player].clock = g_ow.clock;
  if (!light_seen[player].known) light_seen[player].clock = g_ow.clock - 600;
  light_seen[player].day = day, light_seen[player].known = true;
  return light_seen[player].clock;
}

// A ring of light goes out from whoever it saved.
static void DrawLastLight(const Canvas *c, int first, int count) {
  for (int p = first; p < first + count && p < kOwPlayers; p++) {
    uint32_t t = g_ow.clock - LightSaved(OwZonePlayer(p));
    if (t >= 48) continue;
    int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 - (int16)mirror_current_layer1_xpos;
    int y = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 20 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    int r = 6 + (int)t * 2, in = r - 9 + (int)t / 6;
    for (int j = -r; j <= r; j++)
      for (int i = -r; i <= r; i++) {
        int d = i * i + j * j;
        if (d <= r * r && d >= in * in && (t < 20 || ((i + j) & 1)))
          Fill(c, x + i, y + j, 1, 1, d >= (r - 2) * (r - 2) ? 0xffffb354 : d >= (r - 4) * (r - 4) ? 0xffffe784 : 0xfffffbd6);
      }
  }
}

// In the street of the first village: what they say, and then the credits, as signs over a village that goes on with its day.
static void HomeHud(const Canvas *c, int player) {
  uint32_t at = g_ow.story.home_at[player], t = g_ow.clock + 1 - at;
  OwVillage v = {0};
  if (!at || g_ow.arena || t > 3600 || !(v = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16))).count) return;
  int level, count = IntMin(v.count, 5), n = 0;
  const OwFolk *f = OwFolkBest(&g_ow.folks, 1u << player, &level), *guide = OwFolkFind(&g_ow.folks, v.left, kNpcGuide);
  int32_t left = f ? f->left : v.left;
  int home = f ? f->home : kNpcInnkeeper, gen = f ? f->gen : 0;
  const char *says = kNpcNames[OwHash3(g_ow.seed + 111, v.left, kNpcGuide + 8 * (guide ? guide->gen : 0)) % 32];
  OwVillage theirs = OwVillageAt(g_ow.seed, left);
  OwPersona who;
  const char *friend = kNpcNames[OwWhoLives(&g_ow.towns, g_ow.seed, left, home, IntMin(theirs.count, 5), gen, &who) % 32];
  bool lost = false;
  for (int i = 0; i < kFolkMax; i++) lost |= g_ow.folks.rec[i].used && g_ow.folks.rec[i].left == v.left && (g_ow.folks.rec[i].gen > g_ow.folks.rec[i].away || g_ow.folks.rec[i].died);
  char page[kEndPages + 4][80];
  snprintf(page[n++], 80, OwHasTrait(&who, kTraitGruff) ? "%s: Took you long enough.\nSoup's hot. Sit down." : "%s: You're back! You smell of\nsmoke and very good news.", friend);
  snprintf(page[n++], 80, "%s: The fire belongs to nobody\nnow. So, to everybody.", says);
  snprintf(page[n++], 80, "%s: You came to us with empty\nhands. Look at them now.", says);
  if (lost) snprintf(page[n++], 80, "%s: We set a place for those\nwho couldn't stay. Sit too.", says);
  snprintf(page[n++], 80, "%s: So. What will you build\ntomorrow?", says);
  if (t < (uint32_t)n * kEndPage) {
    if (t >= 30) Banner(c, 60, page[t / kEndPage], 0xffffffff);
    return;
  }
  t -= n * kEndPage, n = 0;
  int len = snprintf(page[n], 80, "The fire was freed by\n");
  int party = 0, x, y;
  for (int p = 0; p < kOwPlayers; p++) party += OwZoneMapPosition(p, &x, &y);
  if (party > 4) snprintf(page[n] + len, 80 - len, "%d PLAYERS", party);
  else for (int p = 0, on = 0; p < kOwPlayers; p++)
    if (OwZoneMapPosition(p, &x, &y)) len += snprintf(page[n] + len, 80 - len, on++ ? ", PLAYER %d" : "PLAYER %d", p + 1);
  char place[kOwVillageNameSize];
  OwVillageName(g_ow.seed, v.left, place);
  for (int i = 0, on = 0; i < count; i++) {
    const OwFolk *a = OwFolkFind(&g_ow.folks, v.left, i);
    if (a && a->died) continue;
    if (on++ % 3 == 0) len = snprintf(page[++n], 80, "At home in %s\n", place);
    snprintf(page[n] + strlen(page[n]), 80 - strlen(page[n]), "%s%s", on % 3 == 1 ? "" : ", ", kNpcNames[OwHash3(g_ow.seed + 111, v.left, i + 8 * (a ? a->gen : 0)) % 32]);
  }
  int days = at / kOwDayFrames + 1;
  snprintf(page[++n], 80, "It took %d day%s.\nGoal: Live well.", days, days == 1 ? "" : "s");
  if (t / kEndSign > (uint32_t)n) return;
  const char *sign = page[t / kEndSign];
  int w = IntMax(Measure(strchr(sign, '\n') + 1), (int)(strchr(sign, '\n') - sign) * 6) + 16;
  if (t % kEndSign >= kEndSign - 10 || !Claim((OwHudRect){128 - w / 2, 36, w, 28})) return;
  for (int i = -1; i <= 1; i += 2) Fill(c, 128 + i * (w / 2 - 9), 19, 2, 19, 0xff8c5434);  // Its ropes.
  Plate(c, 128 - w / 2, 36, w, 28, false);
  int split = strchr(sign, '\n') - sign;
  UiText(c, 128 - split * 3, 42, sign, split, 1, Gold);
  Text(c, 128 - Measure(sign + split + 1) / 2, 52, sign + split + 1, Milk);
}

// The one thing to do next: a lesson, then the strongholds in order (SCRIPT 2).
static void GoalText(char *out, size_t size, int player) {
  const OwStory *s = &g_ow.story;
  const char *lesson = OwLessonGoal(g_ow.lesson[player]), *place = OwFortName(OwStoryNextFort(s->beaten));
  if (lesson) snprintf(out, size, "%s", lesson);
  else if (place) snprintf(out, size, "%s %s", s->found & OwStoryBit(OwStoryNextFort(s->beaten)) ? "CLEAR" : "FIND", place);
  else snprintf(out, size, "%s", s->bowser_beaten ? "LIVE WELL" : s->gate_open ? "FACE BOWSER" : "OPEN THE GREAT GATE");
  for (char *p = out; *p; p++) *p = toupper((unsigned char)*p);
}

// A mark at the edge of the picture towards the guide or the stronghold, and over them when they are in it. A stronghold
// nobody has found keeps its secret, but for the first, which the guide has told.
static void GoalArrow(const Canvas *c, int lesson) {
  int next = OwStoryNextFort(g_ow.story.beaten);
  int64_t tx;
  int ty;
  if (lesson == kLessonTalk) {
    const OwTown *t = &g_ow.town;
    const OwNpc *guide = NULL;
    for (int i = 0; i < t->count; i++)
      if (t->actors[i].role == kNpcGuide && t->actors[i].state != kNpcGone && !guide) guide = &t->actors[i];
    if (!guide) return;
    tx = (int64_t)t->left * 16 + guide->x, ty = t->floor * 16 - 58;  // Over the sign that says somebody has a wish.
  } else if (lesson ? lesson == kLessonFort : next && g_ow.story.found & OwStoryBit(next)) {
    int f = 0;
    while (f < OwFortCount() && OwFortDefAt(f)->number != next) f++;
    if (f == OwFortCount()) return;
    const OwFortSite *site = OwFortSiteAt(g_ow.seed, f);
    tx = (int64_t)site->stump * 16 + 8, ty = site->ground * 16 - 56;
  } else return;
  int64_t dx = tx - (int64_t)g_ow.window_x0 * 16 - (int16)mirror_current_layer1_xpos;
  int dy = ty - g_ow.window_y0 * 16 - (int16)mirror_current_layer1_ypos, x, y;
  HudPosition(c->width, dx < -2000 ? -2000 : dx > 2000 ? 2000 : (int)dx, dy < -2000 ? -2000 : dy > 2000 ? 2000 : dy, &x, &y);
  int left = 10 - c->offset, right = 246 + c->offset, side = x < left ? -1 : x > right, up = side ? 0 : y < 46 ? -1 : 1;
  x = side ? (side < 0 ? left : right) : x, y = side ? 104 : y < 46 ? 46 : y > 176 ? 176 : y;
  int bob = (g_ow.clock >> 3 & 3) == 3 ? 1 : 0;
  for (int pass = 0; pass < 2; pass++)
    for (int j = 0; j < 5; j++) {  // A triangle, point first.
      int out = 1 - pass, half = j + out;
      if (side) Fill(c, x + side * (4 - j + bob) - out, y - half, 1 + 2 * out, 2 * half + 1, pass ? Mint : 0xff10141c);
      else Fill(c, x - half, y + up * (4 - j + bob) - out, 2 * half + 1, 1 + 2 * out, pass ? Mint : 0xff10141c);
    }
}

static struct { int fort, frames, gift, gift_of, news; unsigned rewards, free; } seen[kOwPlayers] = {{-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {-1}};

static struct { int frames; char line[96], direction[48]; } landmark[kOwPlayers];

void OwHudLandmark(int player, int kind, int x, int y, int number) {
  char *line = landmark[player].line, *direction = landmark[player].direction;
  landmark[player].frames = 300;
  *direction = 0;
  if (kind == kTower) {
    if (!number) { strcpy(line, "Spyglass: All seven towers found."); return; }
    int f = 0;
    while (f < kFortCastle && OwFortDefAt(f)->number != number) f++;
    snprintf(line, 96, "Spyglass: Far off, a dark tower.\n%s, to the %s.", OwFortName(number),
             OwFortSiteAt(g_ow.seed, f)->stump < x ? "left" : "right");
    return;
  }
  static const char *const names[] = {"Flooded maze", "Lava cave", "Ghost cellar", "Castle ruins", "Mushroom grotto", "Root hollow"};
  static const char *const diary[] = {
    "Diary: Day 9. Found glowing caps.\nThey throw rocks back at me.",
    "Diary: Day 12. The walls down here\nare wet. I can hear bells.",
    "Diary: Day 15. A door I opened\nopened me back. Leaving.",
    "Diary: Day 20. So hot my lunch\ncooked itself. No complaint."
  };
  int dx, b = OwDiaryPocket(g_ow.seed, x, y, &dx);
  int page = b == kBiomeIdFloodedMaze ? 1 : b == kBiomeIdLavaCave ? 3 :
             b == kBiomeIdGhostCellar || b == kBiomeIdCastleRuins ? 2 : 0;
  strcpy(line, diary[page]);
  if (b != kBiomeIdCount)
    snprintf(direction, 48, "%s, %s.", names[b - kBiomeIdFloodedMaze], dx < 0 ? "to the left" : dx ? "to the right" : "here");
}

void OwHudSpoils(int player, int count, int item, int gems, int coins) {
  char more[16] = "";
  if (gems) snprintf(more, sizeof(more), "%d gems, ", gems);
  snprintf(landmark[player].line, sizeof(landmark[player].line), "Won again: %d %s%s,\n%s%d coins.", count, OwItem(item)->name, count == 1 ? "" : "s", more, coins);
  *landmark[player].direction = 0;
  landmark[player].frames = 480;
}

// Ticket 085. A new key, for everyone wherever they are, once the boss has had his last word; the name of the stronghold
// this player walked into; and what was in the reward chest. The last two are kept here and are only a picture.
static void FortHud(const Canvas *c, int player) {
  if (landmark[player].frames) {
    landmark[player].frames--;
    Banner(c, 30, landmark[player].line, Gold);
    if (*landmark[player].direction) Banner(c, 56, landmark[player].direction, Milk);
  }
  const OwStory *s = &g_ow.story;
  const OwFortMan *m = &g_ow.forts.man[player];
  uint32_t since = g_ow.clock + 1 - s->key_clock;
  char text[64];
  if (s->last_key == kOwCastle) {
    if (since >= 150 && since < 630) Banner(c, 58, "The great gate is open!\nBowser stopped snoring.", Gold);
  } else if (OwFortName(s->last_key) && since >= 150 && since < 630) {
    int left = kOwKeyCount - __builtin_popcount(s->beaten);
    int n = snprintf(text, sizeof(text), "%s has fallen!\n", OwFortName(s->last_key));
    if (left) snprintf(text + n, sizeof(text) - n, "%d key%s to go.", left, left == 1 ? "" : "s");
    else snprintf(text + n, sizeof(text) - n, "A pipe rose by the first village.");
    Banner(c, 58, since < 390 ? text : OwFortNews(s->last_key), Gold);
  }
  int fort = m->fort && m->room ? m->fort : 0;
  static const char *const gifts[] = {NULL, "Heavy boots: stomps hit twice\nas hard. Down in the air: BAM!",
                                      "Bounce cap: put it down with place,\nland on it, hold jump to go high.",
                                      "Tide charm: swim twice as\nfast while you wear it.",
                                      "Cloud jar: throw a bridge over a gap\nwith place. It lasts 8 seconds.",
                                      "Ghost lamp: shows what is hidden.\nGhosts take double damage.",
                                      "Wide glove: picks and shovels dig\n3 by 3, at the slowest one's pace.",
                                      "Ember cloak: lava can't burn you.\nWalk on it like on ground.",
                                      "Last light: once a day, a hit that\nwould end you leaves you at 6 HP.",
                                      "Trowel: on your belt it builds far,\nfast, and three blocks in a row.",
                                      "Lantern: worn, it lights the dark\naround you wherever you go.",
                                      "Swift shoes: you are at full\nspeed in half the time.",
                                      "Miner charm: every block\nbreaks a quarter faster."};
  for (int n = 1; n < countof(gifts); n++)
    if (s->rewards[player] & ~seen[player].rewards & OwStoryReward(n) && seen[player].fort >= 0) seen[player].gift = 300, seen[player].gift_of = n;
  seen[player].rewards = s->rewards[player];
  if (seen[player].gift && seen[player].gift--) {
    const char *gift = gifts[seen[player].gift_of];
    if (seen[player].gift_of <= 7 || OwIsHouse(seen[player].gift_of)) {  // Ticket 219: both are named.
      snprintf(text, sizeof(text), "%.*s and life heart", (int)strcspn(gift, ":"), gift);
      Banner(c, 30, text, Gold);
    }
    Banner(c, 30, gift, Gold);
  }
  if (g_ow.clock - LightSaved(player) < 240) Banner(c, 30, "Your last light saved you!\nIt burns again tomorrow.", Gold);
  if (s->bowser_beaten && !seen[player].free && seen[player].fort >= 0 && !g_ow.arena) seen[player].news = 480;
  seen[player].free = s->bowser_beaten;
  if (seen[player].news && seen[player].news--) Banner(c, 58, "The Underhearth burns free!\nCome to the first village.", Gold);
  QuestNews(c, player, seen[player].fort >= 0);
  HomeHud(c, player);
  // The gate speaks for itself. Nobody has to press anything for it.
  const OwFortPart *door = m->fort == kFortCastle + 1 && m->room ? OwFortGateOf(kFortCastle, m->room) : NULL;
  if (m->alive && door && abs(m->x - door->x * 16) < 6 * 16 && !g_ow.arena && !seen[player].gift) {
    if (m->room == 1 && !s->castle_open) {
      snprintf(text, sizeof(text), "Seven locks, %d still dark.\nBehind it, something snores.", kOwKeyCount - __builtin_popcount(s->beaten));
      Banner(c, 150, text, 0xffffffff);
    }
  }
  int friend_x, friend_y, role, level;
  unsigned there = OwLastLantern(&friend_x, &friend_y);
  if (there >> player & 1 && door && !seen[player].gift) {  // Ticket 273: who waits under the roof (SCRIPT 8.5), and whether he is up there.
    if (!s->bowser_beaten) {
      unsigned who = OwArenaFriend(there, &role, &level);
      bool later = g_ow.clock % 480 >= 240;
      if (level < kLevelFriend) snprintf(text, sizeof(text), "%s: No friends came? I did.\nSo that's one.", kNpcNames[who % 32]);
      else snprintf(text, sizeof(text), later ? "%s: I've got food and a good\narm. You do the jumping." : "%s: Did you think we'd let you\ndo this part alone?", kNpcNames[who % 32]);
      if (abs(m->x - (door->x - 3) * 16) < 5 * 16) Banner(c, 150, text, 0xffffffff);
    } else if (abs(m->x - door->x * 16) < 3 * 16) {
      int days = OwBowserAway();
      if (days) snprintf(text, sizeof(text), "It is quiet up there.\nFor %d more day%s.", days, days == 1 ? "" : "s");
      else snprintf(text, sizeof(text), "He is back on his roof!\nFor materials. The world is safe.");
      Banner(c, 150, text, 0xffffffff);
    }
  }
  const OwFortDef *home = m->fort && m->room ? OwFortDefAt(m->fort - 1) : NULL;
  for (int i = 0; m->alive && home && m->room == home->rooms && !g_ow.arena && i < home->room[m->room - 1].count; i++) {  // Ticket 269: what the bell does.
    const OwFortPart *p = &home->parts[home->room[m->room - 1].first + i];
    static const char *const notes[kOwKeyCount + 1] = {NULL,  // Three are SCRIPT 10's.
      "ME GONE. ME LEAVE CHEST.\nCHEST WAS EMPTY JOKE. IS NOT.", "Gone home. The floor there\nstays flat. Mostly. Iggy", "To whom it concerns, and\nit concerns everyone. Morton",
      "Left my ball outside.\nIf it moves, it's me! Lemmy", "The last movement was\nmy own, downstairs. Ludwig", "Fell up. Came down.\nThe roof still owes me. Roy", "Moved to a warmer place.\nDon't write. Wendy"};
    if (p->kind == kFortNote && abs(m->x - p->x * 16) <= 12 && home->number <= kOwKeyCount) Banner(c, 150, notes[home->number], Fog);
    int when = OwFortRematch(m->fort - 1);
    if (p->kind != kFortBell || abs(m->x - p->x * 16) > 24 || !when) continue;
    if (when == 2) snprintf(text, sizeof(text), "%s needs a rest.\nThe bell works again tomorrow.", kOwBossDefs[home->number].name);
    else snprintf(text, sizeof(text), "Ring for a rematch: %s\ncomes back, for materials.", kOwBossDefs[home->number].name);
    Banner(c, 150, text, 0xffffffff);
  }
  static struct { unsigned lit; int frames, of; } torch[kOwPlayers];  // Room "Seven doors": a line for each torch (SCRIPT 8).
  static const char *const lines[kOwKeyCount] = {"Root. It pushes up through\nanything, given time.", "Spore. It lands anywhere and\nmakes a home of it.", "Tide. It goes out.\nIt comes back.",
                                                 "Sky. Nobody owns it.\nMany have tried.", "Lantern. Small light,\nlong night, good trade.", "Stone. It remembers\neveryone who built it.",
                                                 "Ember. Share it, and you\nhave more, not less."};
  unsigned lit = g_ow.forts.save[kFortCastle].locks, now = lit & ~torch[player].lit;
  if (now && fort == kFortCastle + 1 && seen[player].fort >= 0) torch[player].of = __builtin_ctz(now), torch[player].frames = 240;
  torch[player].lit = lit;
  if (torch[player].frames && torch[player].frames--) Banner(c, 30, lines[torch[player].of], 0xffffffff);
  static struct { unsigned beaten, frames; } goal[kOwPlayers];
  int lesson = g_ow.lesson[player] & kLessonStep;
  unsigned won = s->beaten | s->gate_open << 8 | s->bowser_beaten << 9 | lesson << 10;
  if (goal[player].beaten != won || g_ow.clock == 1) {
    goal[player].beaten = won;
    goal[player].frames = 300;
  }
  if (!fort && !g_ow.arena && !g_ow.dialogue.player[player].line) {
    if (lesson == kLessonTalk || lesson == kLessonFort || goal[player].frames) GoalArrow(c, lesson);
    if (goal[player].frames) {
      goal[player].frames--;
      GoalText(text, sizeof(text), player);
      char line[64];
      snprintf(line, sizeof(line), "GOAL: %s", text);
      Banner(c, 18, line, Mint);
    }
  }
  if (fort != seen[player].fort) seen[player].fort = fort, seen[player].frames = fort ? 180 : 0;
  if (seen[player].frames && seen[player].frames--) Banner(c, 8, OwFortName(OwFortDefAt(fort - 1)->number), 0xffffffff);
}

static const char *QuestName(const OwQuestEntry *e) {
  const OwFolk *a = OwFolkFind(&g_ow.folks, e->left, e->home);
  OwPersona who;
  return kNpcNames[OwWhoLives(&g_ow.towns, g_ow.seed, e->left, e->home, 5, a ? a->gen : 0, &who) % 32];
}

// Ticket 232: "10 GOOMBAS DONE", once, when the last one falls. Drawing only.
static void QuestNews(const Canvas *c, int player, bool ready) {
  static struct { unsigned done; int frames; char text[48]; } seen[kOwPlayers];
  unsigned done = 0;
  for (int i = 0; i < kQuestSlots; i++) {
    const OwQuestEntry *e = &g_ow.quests.e[player][i];
    OwQuest q = e->used ? OwQuestOf(g_ow.seed, e) : (OwQuest){0};
    if (!e->used || q.kind != kQuestDefeat || e->count < q.n) continue;
    done |= 1u << i;
    if (!ready || seen[player].done >> i & 1) continue;
    char what[32];
    OwQuestText(q, what, sizeof(what));
    snprintf(seen[player].text, sizeof(seen[player].text), "%s DONE\n%s", strchr(what, ' ') + 1, QuestName(e));
    seen[player].frames = 240;
  }
  seen[player].done = done;
  if (seen[player].frames && seen[player].frames--) Banner(c, 46, seen[player].text, Gold);
}

// Display only. The contents are a copy at death, independent of later pickups.
typedef struct LossNotice {
  uint32_t clock, coins;
  uint8_t active, stacks, item[kSatchelSlots], count[kSatchelSlots];
} LossNotice;
static LossNotice notices[kOwPlayers];

typedef struct CraftNotice {
  uint32_t clock;
  int recipe;
} CraftNotice;
static CraftNotice crafts[kOwPlayers];

void OwHudCraft(int player, int recipe) {
  crafts[player] = (CraftNotice){g_ow.clock, recipe + 1};
}

void OwHudLoss(int player, uint32_t coins, const OwInv *before, const OwInv *after) {
  LossNotice *n = &notices[player];
  *n = (LossNotice){.clock = g_ow.clock, .coins = coins, .active = 1};
  for (int i = 0; i < kOwSlots; i++)
    if (before->count[i] && !after->count[i])
      n->item[n->stacks] = before->item[i], n->count[n->stacks++] = before->count[i];
  if (before->hcount && !after->hcount)
    n->item[n->stacks] = before->hitem, n->count[n->stacks++] = before->hcount;
  const uint8_t was[] = {before->equip, before->helm, before->vest, before->acc[0], before->acc[1]};
  const uint8_t is[] = {after->equip, after->helm, after->vest, after->acc[0], after->acc[1]};
  for (int i = 0; i < countof(was); i++)
    if (was[i] && !is[i]) n->item[n->stacks] = was[i], n->count[n->stacks++] = 1;
}

static OwTally tallies[kOwPlayers];

// Ticket 275: what was just picked up, above this player's hotbar: at the right, but on the left for the left-hand
// player of a shared screen, and under the hotbar when that one is at the top.
static void Pickups(const Canvas *c, int slot, int n, int seat) {
  const OwInv *v = &g_ow.inv[slot];
  int player = OwZonePlayer(slot);
  const OwTalk *talk = &g_ow.dialogue.player[player];
  bool panel = v->open || g_ow.map.cursor[player].open || g_ow.chests.menu[player].index ||
               g_ow.well_menu[player].open || talk->line || g_ow.acts[slot].bed_question;
  OwTally *t = &tallies[player];
  OwTallyUpdate(t, g_ow.clock, v, g_ow.coins[slot], v->open || g_ow.well_menu[player].open || OwShopOpen(talk->line), panel);
  if (panel) return;
  bool top = n > 2 && seat < 2, left = n > 1 && !(seat & 1);
  OwBelt b = OwBeltLayout(256 + 2 * c->offset, n, seat, v->selected);
  int y = top ? b.y + b.size + 31 : b.y - (n > 2 ? 47 : 32), step = top ? 15 : -15;
  if (!top && y > OwSayTop() - 15) y = OwSayTop() - 15;  // Over what the others say.
  for (int i = 0; i < t->lines; i++) {
    const OwTallyLine *line = &t->line[top ? i : t->lines - 1 - i];  // The newest is lowest.
    char text[32];
    snprintf(text, sizeof(text), "%s +%d", line->item ? OwItem(line->item)->name : "COINS", line->n);
    int w = Measure(text) + 21, x = left ? 3 - c->offset : 253 + c->offset - w;
    while (y >= 18 && y <= 208 && !Claim((OwHudRect){x, y, w, 14})) y += step;
    if (y < 18 || y > 208) break;
    Plate(c, x, y, w, 14, false);
    if (line->item) SizedIcon(c, x + 3, y + 1, line->item, 12, false);
    else CoinIcon(c, x + 6, y + 3);
    Text(c, x + 17, y + 4, text, line->item ? Milk : Gold);
    y += step;
  }
}

// Another world starts: what these pictures remember of the last one would show as news.
void OwHudReset(void) {
  memset(landmark, 0, sizeof(landmark));
  g_ow_online_crop = mouse_crop = (OwPane){0};
  g_hud_width = 256;
  menu_badge = (OwHudRect){0};
  memset(light_seen, 0, sizeof(light_seen));
  memset(notices, 0, sizeof(notices));
  memset(crafts, 0, sizeof(crafts));
  memset(tallies, 0, sizeof(tallies));
  memset(seen, 0, sizeof(seen));
  for (int p = 0; p < kOwPlayers; p++) seen[p].fort = -1;
}

static void DrawLoss(const Canvas *c, int player, int row) {
  LossNotice *n = &notices[player];
  if (!n->active) return;
  // Ticket 222: where the newest death bag lies, from where its owner stands now.
  char where[44] = "";
  const OwSatchel *bag = NULL;
  for (int i = 0; i < g_ow.satchels.used; i++)
    if (g_ow.satchels.bag[i].death && g_ow.satchels.bag[i].owner == player) bag = &g_ow.satchels.bag[i];
  int px, py;
  if (bag && g_ow.satchels.difficulty != kDeathEasy && OwZoneMapPosition(player, &px, &py)) {
    int dx = bag->x - px, dy = bag->y - py;
    int len = snprintf(where, sizeof(where), "YOUR BAG IS %d %s", abs(dx), dx < 0 ? "WEST" : "EAST");
    if (abs(dy) > 10) snprintf(where + len, sizeof(where) - len, ", %d %s", abs(dy), dy < 0 ? "UP" : "DOWN");
  }
  if (g_ow.clock - n->clock >= (where[0] ? 600 : 240)) return;
  int h = where[0] ? 36 : 27, y = 28 + row * (h + 3);
  while (y <= 221 - h && !Claim((OwHudRect){16, y, 224, h})) y += 3;
  if (y > 221 - h) return;
  char line[40];
  snprintf(line, sizeof(line), "P%d LOST %u COINS", player + 1, n->coins);
  Plate(c, 16, y, 224, h, false);
  Text(c, 20, y + 2, line, 0xffffce66);
  if (where[0]) Text(c, 20, y + 27, where, 0xffffffff);
  int start = (g_ow.clock - n->clock) / 80 * 13;
  if (start >= n->stacks) start = 0;
  for (int i = start; i < n->stacks && i < start + 13; i++)
    Stack(c, 20 + 16 * (i - start), y + 10, n->item[i], n->count[i]);
}

// Original ticket 167 pixel art. Leather flap, brass clasp and a red flap for deaths.
static void SatchelIcon(const Canvas *c, int x, int y, bool death) {
  static const char art[16][17] = {
    "................", ".....111111.....", "....13444431....", "....11....11....",
    "..111111111111..", ".13444444444431.", ".14333333333321.", ".13333355333321.",
    ".12333166133221.", "..122215512221..", "..131111111121..", "..143332233321..",
    "..133332233321..", "..122222222221..", "...1111111111...", "................",
  };
  const uint32_t colors[] = {0, 0xff291828, 0xff783633, death ? 0xffdb3941 : 0xffc76931,
                             death ? 0xffff8871 : 0xffffb354, 0xffffce30, 0xfffff8ba};
  for (int j = 0; j < 16; j++)
    for (int i = 0; i < 16; i++)
      if (art[j][i] != '.') Fill(c, x + i, y + j, 1, 1, colors[art[j][i] - '0']);
}

static void DrawSatchels(const Canvas *world, const Canvas *hud, int first, int count) {
  if (g_ow.arena) return;
  int left = -hud->offset, right = 240 + hud->offset;
  for (int i = 0; i < g_ow.satchels.used; i++) {
    const OwSatchel *b = &g_ow.satchels.bag[i];
    int64_t dx = ((int64_t)b->x - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos;
    int dy = (b->y - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    if (dx < -4096 || dx > 4096 || abs(dy) > 4096) continue;
    int x, y;
    HudPosition(world->width, dx, dy, &x, &y);
    if (x >= left && x <= right && y >= 0 && y <= 208) {
      SatchelIcon(world, dx, dy, b->death);
    } else if (b->death) {
      for (int j = first; j < first + count && j < kOwPlayers; j++)
        if (b->owner == OwZonePlayer(j) && (pane_crop.w || !g_ow_zones || b->owner == OwZoneLocalPlayer()))
          SatchelIcon(hud, IntMax(left, IntMin(right, x)), IntMax(0, IntMin(208, y)), true);
    }
  }
}


static void KitHeader(const Canvas *c, int player, OwHudRect b, int page, int station) {
  Plate(c, b.x, b.y, b.w, b.h, false);
  bool small = b.w == 128;
  int x = b.x + (small ? 4 : 8), y = b.y + (small ? 4 : 6);
  char seat[] = "P1";
  seat[1] += player;
  Text(c, x, y + (small ? 1 : 4), seat, Milk);
  x += small ? 14 : 22;
  char back[16];
  const char *names[] = {"PACK", station && !small ? OwStationName(station) : "CRAFT", "MAP"};
  for (int i = 0; i < 3; i++)
    x = KitButton(c, player, kPackTab + i, (OwHudRect){x, y, small ? Measure(names[i]) + 3 : station ? (i == 1 ? 76 : 37) : 50, small ? 10 : 15}, names[i], page == i);
  KitButton(c, player, kPackClose, (OwHudRect){x, y, small ? 15 : 54, small ? 10 : 15},
            small ? "X" : Prompt(back, player, kGamepadBtn_A, "", OwPromptOnPad(player) ? "BACK" : "CLOSE"), false);
}

enum MapMark { You, Friend, Bed, Town, Well, Fort, Won, Bag, Pin, Pipes, Landmark, Marks };
static const char *const kMapNames[Marks] = {"YOU","PAL","BED","TOWN","WELL","FORT","WON","BAG","PIN","PIPE","LAND"};
static const uint32_t kMapInk[Marks] = {
  0xffffffff, 0xff70ecff, 0xffff99db, 0xff93ef69, 0xffac94ff, 0xffff5544, 0xffffae53, 0xffcd9054, Gold, 0xffff7f8f, Mint
};

typedef struct {
  const Canvas *c;
  int mid, height, scale, x, y, centre, width;
} MapView;

static void MapDot(const Canvas *c, int x, int y, int mark) {
  Fill(c, x - 3, y - 3, 7, 7, 0xff10141c);
  char letter[2] = {kMapNames[mark][0], 0};
  if (mark == Pin) letter[0] = '!';
  if (mark == Bag) letter[0] = 'S';
  if (mark == Won) letter[0] = 'X';
  if (mark == Pipes) letter[0] = 'U';
  Text(c, x - 2, y - 3, letter, kMapInk[mark]);
}

static void MapMarkAt(const MapView *v, int wx, int wy, int mark) {
  int64_t dx = ((int64_t)wx - v->x) * v->scale, dy = ((int64_t)wy - v->y) * v->scale;
  if (llabs(dx) <= v->width / 2 - 4 && llabs(dy) <= v->height / 2 - 4)
    MapDot(v->c, v->centre + dx, v->mid + dy, mark);
}

// Ticket 262: everyone who plays, by face and number. Whoever is outside the shown part waits at its edge, with an
// arrow that points to them. The viewer comes last, over the others, who step aside.
static void MapPlayers(const MapView *v, int viewer) {
  struct { int x, y, sx, sy, p; } at[kOwPlayers];
  int n = 0;
  int w = v->width / 2 - 12, h = v->height / 2 - 17;
  for (int i = 0; i < kOwPlayers; i++) {
    int p = (viewer + i) % kOwPlayers, wx, wy;
    if (!OwZoneMapPosition(p, &wx, &wy)) continue;
    int64_t dx = ((int64_t)wx - v->x) * v->scale, dy = ((int64_t)wy - v->y) * v->scale;
    int sx = dx < -w ? -1 : dx > w, sy = dy < -h ? -1 : dy > h;
    int x = sx ? sx * w : (int)dx, y = sy ? sy * h : (int)dy;
    int step = x > 0 ? -16 : 16;  // Beside someone who is already there, towards the middle of the map.
    for (int k = 0; k < n; k++)
      if (abs(at[k].x - x) < 14 && abs(at[k].y - y) < 20) x += step, k = -1;
    at[n].x = x, at[n].y = y, at[n].sx = sx, at[n].sy = sy, at[n++].p = p;
  }
  while (n--) {
    int x = v->centre + at[n].x, y = v->mid + at[n].y, sx = at[n].sx, sy = at[n].sy, p = at[n].p;
    uint32_t face[256], ink = kMapInk[p == viewer ? You : Friend];
    SmwPlayerFace(p, face);
    for (int pass = 0; pass < 2; pass++)
      for (int j = 0; j < 256; j++)
        if (face[j]) Fill(v->c, x - 8 + j % 16 - !pass, y - 12 + j / 16 - !pass, pass ? 1 : 3, pass ? 1 : 3, pass ? face[j] : 0xff10141c);
    char tag[] = {'P', '1' + p, 0};
    Fill(v->c, x - 7, y + 4, 14, 9, 0xff10141c);
    Text(v->c, x - 5, y + 5, tag, ink);
    for (int j = 0; j < 4; j++) {
      if (sx) Fill(v->c, x + sx * (12 - j), y - 4 - j, 1, 2 * j + 1, ink);
      if (sy) Fill(v->c, x - j, y + (sy > 0 ? 16 - j : j - 16), 2 * j + 1, 1, ink);
    }
  }
}

static uint32_t MapColour(int t) {
  static const uint32_t natural[] = {
    0xff284560, 0xff86bd58, 0xff97643e, 0xff626575, 0xffdfbe70, 0xff86818a, 0xffb16446, 0xff624731,
    0xffeefaff, 0xff94d8fa, 0xffef945a, 0xffc7a69d, 0xffcde1ed, 0xffffcd44, 0xffe682fd, 0xff353441
  };
  if (t <= kMatBedrock) return natural[t];
  if (t == kOwWater) return 0xff368bdf;
  if (t == kOwLava) return 0xfffe5824;
  if (t == kMatSpikes) return 0xffc8ccd8;
  if (OwFoliage(t) || t == kMatLeaf) return 0xff498759;
  return OwPassable(t) ? 0xff40556b : 0xffc39164;
}

static void MapTerrain(const MapView *v, int *budget) {
  int z = v->scale, half = v->width / 2 / z, rows = v->height / 2 / z;
  int x0 = v->x - half, y0 = v->y - rows;
  for (int cy = y0 >> 5; cy <= (v->y + rows - 1) >> 5; cy++) {
    for (int cx = x0 >> 5; cx <= (v->x + half - 1) >> 5; cx++) {
      if (!OwMapSeen(&g_ow.map.explored, cx, cy)) continue;
      // Bound cold generation across all panels. Read edits live, including unflushed window tiles.
      if (!OwChunkCached(g_ow.seed, cx, cy)) {
        if (!*budget) continue;
        --*budget;
        OwGenTile(g_ow.seed, cx * 32, cy * 32);
      }
      for (int y = IntMax(y0, cy * 32); y < IntMin(v->y + rows, cy * 32 + 32); y++)
        for (int x = IntMax(x0, cx * 32); x < IntMin(v->x + half, cx * 32 + 32); x++) {
          if (!OwInWorld(x)) continue;
          int t = g_ow.arena ? OwWorldTile(&g_ow.edits, g_ow.seed, x, y) : OwTileAt(x, y - g_ow.window_y0);
          Fill(v->c, v->centre + (x - v->x) * z, v->mid + (y - v->y) * z, z, z, MapColour(t));
        }
    }
  }
}

// Ticket 235: quest art, 8 x 8.
static void QuestArt(const Canvas *c, int x, int y, const uint8_t row[8], uint32_t color) {
  for (int pass = 0; pass < 2; pass++)
    for (int j = 0; j < 8; j++)
      for (int i = 0; i < 8; i++)
        if (row[j] >> i & 1)
          Fill(c, x + i - !pass, y + j - !pass, pass ? 1 : 3, pass ? 1 : 3, pass ? color : 0xff10141c);
}
static const uint8_t kQuestBang[8] = {0x18, 0x3c, 0x3c, 0x18, 0x18, 0x00, 0x18, 0x18};
static const uint8_t kQuestAsk[8] = {0x3c, 0x66, 0x60, 0x30, 0x18, 0x00, 0x18, 0x18};
static const uint8_t kQuestFlag[8] = {0x1e, 0x7e, 0xfe, 0x1a, 0x02, 0x02, 0x02, 0x07};
static const uint8_t kQuestTick[8] = {0x00, 0x80, 0xc0, 0x61, 0x33, 0x1e, 0x0c, 0x00};

static int SlotOf(int player) {
  for (int s = 0, n = g_ow_zones ? OwZoneSlots() : kOwPlayers; s < n; s++)
    if (OwZonePlayer(s) == player) return s;
  return -1;
}

static bool QuestDone(const OwQuestEntry *e, int player, int slot, char *text, size_t size) {
  OwQuest q = OwQuestOf(g_ow.seed, e);
  int have = OwQuestHave(q, &g_ow.story, &g_ow.inv[slot], e, player);
  if (text) OwQuestShort(q, have, text, size);
  return have >= q.n;
}

// Flags on the villages that wait for something, and a list of what.
static void MapQuests(const MapView *v, int p, int top) {
  int slot = SlotOf(p), lines = 0, wide = 0;
  if (slot < 0) return;
  char text[kQuestSlots][48];
  bool done[kQuestSlots];
  for (int i = 0; i < kQuestSlots; i++) {
    const OwQuestEntry *e = &g_ow.quests.e[p][i];
    if (!e->used) continue;
    OwVillage town = OwSettlementAt(&g_ow.towns, g_ow.seed, e->left + 1);
    int64_t dx = (((int64_t)town.left + town.right) / 2 - v->x) * v->scale, dy = ((int64_t)town.floor - 3 - v->y) * v->scale;
    if (town.count && llabs(dx) <= v->width / 2 - 8 && llabs(dy) <= v->height / 2 - 8)
      QuestArt(v->c, v->centre + dx - 1, v->mid + dy - 8, kQuestFlag, Gold);
    char what[32];
    done[lines] = QuestDone(e, p, slot, what, sizeof(what));
    snprintf(text[lines], sizeof(text[0]), "%s %s", QuestName(e), what);
    if (Measure(text[lines]) + 18 > v->width) snprintf(text[lines], sizeof(text[0]), "%s", what);  // A quarter pane.
    wide = IntMax(wide, Measure(text[lines]));
    lines++;
  }
  if (!lines) return;
  int x = v->centre - v->width / 2 + 2;
  Fill(v->c, x, top + 2, wide + 16, lines * 10 + 3, 0xff10141c);
  for (int i = 0; i < lines; i++) {
    int y = top + 5 + i * 10;
    if (done[i]) QuestArt(v->c, x + 3, y - 1, kQuestTick, Mint);
    Text(v->c, x + 13, y, text[i], done[i] ? Mint : Milk);
  }
}

static void MapPanel(const Canvas *c, int p, OwHudRect b, int *budget) {
  const OwMap *map = &g_ow.map;
  const OwMapCursor *m = &map->cursor[p];
  const OwExplored *e = &map->explored;
  KitHeader(c, p, b, 2, 0);
  int top = b.y + (compact ? 16 : 27), footer = b.y + b.h - (compact ? 18 : 62);
  MapView v = {c, (top + footer) / 2, footer - top, 1 << m->zoom, m->x, m->y,
               b.x + b.w / 2, b.w - (compact ? 8 : 16)};
  Fill(c, v.centre - v.width / 2, top, v.width, v.height, Ink);
  MapTerrain(&v, budget);
  if (g_ow.rules & kOwLandmarks) {
    for (int k = 1; k < kLandmarkKinds; k++) {
      int pitch = OwLandmarkPitch(k);
      for (int i = OwWorldLeft() / pitch - 1; i <= OwWorldRight() / pitch; i++) {
        OwLandmark a = OwLandmarkIn(g_ow.seed, k, i);
        if (a.kind && OwMapSeen(&g_ow.map.explored, a.x >> 5, (a.y - 1) >> 5))
          MapMarkAt(&v, a.x, a.y - 1, Landmark);
      }
    }
  }
  for (unsigned i = 0; i < e->towns; i++) {
    int x = e->town_x[i], y = e->town_y[i];
    MapMarkAt(&v, x, y, Town);
    if ((g_ow.story.beaten & OwStoryBit(4)) && llabs((int64_t)x - v.x) < v.width && y < 192)
      MapMarkAt(&v, OwVillageWell(g_ow.seed, x), y, Well);
  }
  for (unsigned i = 0; i < g_ow.wells.count; i++) {
    int x = g_ow.wells.x[i];
    if (llabs((int64_t)x - v.x) < v.width)
      MapMarkAt(&v, x, OwSurface2(g_ow.seed, x), Well);
  }
  for (uint32_t i = 0; i < g_ow.towns.count; i++)
    MapMarkAt(&v, g_ow.towns.site[i].x, g_ow.towns.site[i].y, Town);
  for (unsigned i = 0; i < g_ow.wells.pipes; i++)
    MapMarkAt(&v, g_ow.wells.pipe[i].x, g_ow.wells.pipe[i].y, Pipes);
  for (int i = 0; i < OwFortCount(); i++) {
    int bit = OwStoryBit(OwFortDefAt(i)->number);
    bool house = i >= kFortHouse;
    if (i == kFortCastle && g_ow.story.pipe_x)
      MapMarkAt(&v, g_ow.story.pipe_x, OwSurface2(g_ow.seed, g_ow.story.pipe_x), g_ow.story.gate_open ? Won : Fort);
    if (!(i >= kFortLookout ? g_ow.story.minis & OwStorySide(OwFortDefAt(i)->number, kOwMiniLookout) : house ? g_ow.story.minis >> (i - kFortHouse) & kOwMiniHouse : g_ow.story.found & bit)) continue;
    const OwFortSite *site = OwFortSiteAt(g_ow.seed, i);
    MapMarkAt(&v, site->stump, site->ground, (house ? OwStoryBossBeaten(OwFortDefAt(i)->number) : g_ow.story.beaten & bit) ? Won : Fort);
  }
  if (g_ow.beds.valid[p]) MapMarkAt(&v, g_ow.beds.x[p], g_ow.beds.y[p] - 1, Bed);
  if (e->pin_y[p]) MapMarkAt(&v, e->pin_x[p], e->pin_y[p] - 1, Pin);
  // Ticket 222: a player's own death bags lie over every mark but their own.
  for (int i = 0; i < g_ow.satchels.used; i++) {
    const OwSatchel *b = &g_ow.satchels.bag[i];
    int64_t dx = ((int64_t)b->x - v.x) * v.scale, dy = ((int64_t)b->y - v.y) * v.scale;
    if (b->death && b->owner == p && llabs(dx) <= v.width / 2 - 8 && llabs(dy) <= v.height / 2 - 8)
      SatchelIcon(v.c, v.centre + dx - 8, v.mid + dy - 8, true);
  }
  MapPlayers(&v, p);
  for (int d = -1; d <= 1; d += 2) {
    Fill(c, v.centre + 5 * d, v.mid - 2, 1, 5, kMapInk[Pin]);
    Fill(c, v.centre - 2, v.mid + 5 * d, 5, 1, kMapInk[Pin]);
  }
  const OwSettle *s = &g_ow.settle;
  if (s->here) {  // Ticket 238: how many live in the first village.
    OwVillage town = OwVillageAt(g_ow.seed, s->left);
    int homes = IntMin(town.count, 5), people = 0;
    for (int i = 0; i < homes; i++) people += s->here >> i & 1;
    int64_t dx = (((int64_t)town.left + town.right) / 2 - v.x) * v.scale, dy = ((int64_t)town.floor - v.y) * v.scale;
    if (llabs(dx) <= v.width / 2 - 20 && llabs(dy) <= v.height / 2 - 14) {
      char text[12];
      snprintf(text, sizeof(text), "%d OF %d", people, homes);
      int tx = v.centre + dx - Measure(text) / 2, ty = v.mid + dy + 6;
      Fill(c, tx - 2, ty - 1, Measure(text) + 4, 9, 0xff10141c);
      Text(c, tx, ty, text, Milk);
    }
  }
  MapQuests(&v, p, top);
  if (!compact) {
    for (int i = Bed; i < Marks - !(g_ow.rules & kOwLandmarks); i++) {  // The players need no legend.
      int x = b.x + 13 + (i - Bed) % 5 * 45, y = footer + 6 + (i - Bed) / 5 * 10;
      MapDot(c, x, y, i);
      Text(c, x + 7, y - 3, kMapNames[i], kMapInk[i]);
    }
    char text[48];
    snprintf(text, sizeof(text), "%dX  X%d Y%d", v.scale, v.x, v.y);
    Text(c, b.x + 8, footer + 25, text, Milk);
  }
  int x = b.x + (compact ? 4 : 8), y = b.y + b.h - (compact ? 17 : 24);
  int w = compact ? 28 : 62, h = compact ? 13 : 16;
  char out[16], in[16], pin[16];
  x = KitButton(c, p, kPackPrev, (OwHudRect){x,y,w,h}, compact ? "OUT" : Prompt(out, p, kGamepadBtn_L2, "PGUP", "OUT"), false);
  x = KitButton(c, p, kPackNext, (OwHudRect){x,y,w,h}, compact ? "IN" : Prompt(in, p, kGamepadBtn_R2, "PGDN", "IN"), false);
  KitButton(c, p, kPackMove, (OwHudRect){x,y,compact ? 60 : 104,h}, compact ? "PIN" : Prompt(pin, p, kGamepadBtn_B, "ENTER", "PIN"), false);
}

void OwMapDraw(uint8_t *pixels, int pitch, int width, int scale, int local, int players) {
  Canvas c = {pixels, pitch, scale, (width - 256) / 2};
  const OwMap *map = &g_ow.map;
  int budget = 1;
  for (int p = 0; p < players; p++) {
    if (local >= 0 && p != local) continue;
    if (map->cursor[p].open) {
      MapPanel(&c, p, OwPackBounds(width, p, compact), &budget);
    } else if (map->explored.pin_y[p]) {
      int px, py;
      if (!OwZoneMapPosition(p, &px, &py)) continue;
      int64_t dx = (int64_t)map->explored.pin_x[p] - px;
      int64_t dy = map->explored.pin_y[p] - 1 - py;
      if (!dx && !dy) continue;
      int w = width / 2 - 10, h = 102;
      bool side = llabs(dx) * h >= llabs(dy) * w;
      int64_t dist = side ? llabs(dx) : llabs(dy);
      int x = 128 + dx * (side ? w : h) / dist, y = 112 + dy * (side ? w : h) / dist;
      int sign = (side ? dx : dy) > 0 ? 1 : -1;
      for (int i = 0; i < 6; i++)
        Fill(&c, x - (side ? i * sign : i), y - (side ? i : i * sign),
             side ? 1 : 2 * i + 1, side ? 2 * i + 1 : 1, kMapInk[Pin]);
    }
  }
}

// Ticket 171a: what a Yoshi feels, and the berry a hungry one thinks of while someone is near.
// Ticket 274: what the players show over their heads.
static void EmoteBubble(const Canvas *c, int x, int y, int emote, bool tail) {
  Fill(c, x + 1, y, 13, 13, Ink), Fill(c, x, y + 1, 15, 11, Ink);
  if (tail) Fill(c, x + 5, y + 13, 5, 1, Ink), Fill(c, x + 6, y + 14, 3, 1, Ink);
  Fill(c, x + 1, y + 1, 13, 11, Milk);
  if (tail) Fill(c, x + 6, y + 12, 3, 2, Milk);
  for (int j = 0; j < kEmoteHigh; j++)
    for (int i = 0; i < kEmoteWide; i++) {
      uint32_t color = OwEmotePixel(emote, i, j);
      if (color) Fill(c, x + 2 + i, y + 2 + j, 1, 1, color);
    }
}

static void DrawEmotes(const Canvas *c) {
  if (misc_game_mode != 20) return;
  for (int p = 0; p < OwZoneSlots() && p < kOwPlayers; p++) {
    uint16_t e = g_ow.emote[OwZonePlayer(p)];
    if (!e) continue;
    int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 - (int16)mirror_current_layer1_xpos;
    int y = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    if (x < -200 || x > 456 || y < -32 || y > 256) continue;
    EmoteBubble(c, x - 7, y - 11 - (e >> 3 & 1), e >> 8, true);
  }
}

static void EmoteWheel(const Canvas *c, int width, int slot) {  // Around the player, who stays in sight.
  int at = OwInputWheel(OwZonePlayer(slot)), x, y;
  if (at < 0) return;
  HudPosition(width, (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8 - (int16)mirror_current_layer1_xpos,
              (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y), &x, &y);
  x = IntMax(54 - c->offset, IntMin(202 + c->offset, x)), y = IntMax(44, IntMin(168, y));
  for (int i = 1; i <= kOwEmotes; i++) {
    int right, down;
    OwEmoteAt(i, &right, &down);
    int bx = x + 34 * right - 15, by = y + 32 * down - 10;
    Plate(c, bx, by, 30, 19, at == i);
    Text(c, bx + 4, by + 6, (char[]){'0' + i, 0}, Gold);
    EmoteBubble(c, bx + 12, by + 3, i, false);
  }
}

static void DrawYoshiMoods(const Canvas *c) {
  if (g_ow.arena || misc_game_mode != 20) return;
  for (int i = 0; i < kYoshiMax; i++) {
    const OwYoshi *a = &g_ow.yoshis.rec[i];
    if (!OwYoshiAlive(a) || a->stage == kYoshiEgg || a->place == kYoshiRidden) continue;
    int64_t wx = (int64_t)a->x - (int64_t)g_ow.window_x0 * 16;
    int x = (int)wx - (int16)mirror_current_layer1_xpos;
    int y = a->y - g_ow.window_y0 * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y) - (a->stage == kYoshiBaby ? 16 : 32);
    if (wx < 0 || wx >= kOwWindowW * 16 || x < -200 || x > 456 || y < -32 || y > 256) continue;
    bool near = false;
    for (int p = 0; p < OwZoneSlots(); p++)
      near |= abs((int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 - (int)wx) < 100;
    if (a->emote_left) {
      Emote(c, x - 3, y - 11 - (a->emote_left >> 3 & 1), a->emote);
    } else if (near && OwYoshiWantsFood(a, g_ow.clock)) {
      Fill(c, x - 8, y - 21, 16, 18, 0xff10141c), Fill(c, x - 9, y - 20, 18, 16, 0xff10141c);
      Fill(c, x - 8, y - 20, 16, 16, 0xfff4ecd8);
      Fill(c, x - 1, y - 4, 3, 2, 0xfff4ecd8);
      Icon(c, x - 8, y - 20, 110, false);
    }
  }
}

static int HeadRows(int k) {  // Of its picture above its own position.
  switch (spr_spriteid[k]) {
  case 0x04: case 0x05: case 0x06: case 0x07: case 0x09: return spr_current_status[k] == 9 ? 0 : 12;  // Koopas; 9: in the shell.
  case 0x91: case 0x9A: return 12;                        // Chuck, Sumo Bro.
  case 0x1E: case 0x30: case 0x86: case 0xAB: case 0xBF: return 16;  // Lakitu, Dry Bones, Wiggler, Rex, Mega Mole.
  case 0xC3: return 8;                                    // Porcu-Puffer.
  case 0x70: return 16 * (__builtin_popcount(spr_table00c2[k] & 31) - 5);  // Pokey: what it has lost was on top.
  }
  return 0;
}

// Ticket 265: the ice around an enemy, cracked in its last half second.
static void DrawIce(const Canvas *c, int k) {
  int wide = spr_spriteid[k] == 0x28 ? 64 : spr_spriteid[k] == 0xBF ? 32 : 16, head = HeadRows(k), high = head + (spr_spriteid[k] == 0x28 ? 64 : 16);
  int x = (int16)GetSprXPos(k) - (int16)mirror_current_layer1_xpos - 1;
  int y = (int16)GetSprYPos(k) - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y) - head - 1;
  bool cracked = g_ow.frozen[k] < 30;
  for (int j = 0; j < high + 2; j++)
    for (int i = 0; i < wide + 2; i++) {
      bool rim = !i || !j || i == wide + 1 || j == high + 1, shine = (i + j) % 19 < 1;
      if ((i == 0 || i == wide + 1) && (j == 0 || j == high + 1)) continue;
      if (cracked && (i * 3 + j * 5) % 23 == 0) Fill(c, x + i, y + j, 1, 1, Ink);
      else if (rim || shine) Fill(c, x + i, y + j, 1, 1, rim && (i == wide + 1 || j == high + 1) ? 0xff4890d0 : 0xffd8f8ff);
      else if (!((i | j) & 1)) Fill(c, x + i, y + j, 1, 1, 0xff88d0f8);
    }
}

// Ticket 250: what an enemy has left, for two seconds after each hit. The hits are seen here, from one picture to the
// next, for each player's view: this is for the eye only and no part of the simulation.
static void DrawEnemyHealth(const Canvas *c, int viewer) {
  static struct { uint8_t id, hp; uint32_t hit; } seen[kOwPlayers][12];
  if (misc_game_mode != 20) return;
  for (int k = 0; k < 12; k++) {
    int hp = g_ow.spr_hp[k], max = OwEnemyMaxHp(k);
    bool same = seen[viewer][k].id == spr_spriteid[k];
    if (same && hp < seen[viewer][k].hp) seen[viewer][k].hit = g_ow.clock;
    else if (!same || hp > seen[viewer][k].hp) seen[viewer][k].hit = g_ow.clock - 120;
    seen[viewer][k].id = spr_spriteid[k], seen[viewer][k].hp = hp;
    if (g_ow.frozen[k]) DrawIce(c, k);
    if ((spr_current_status[k] != 8 && spr_current_status[k] != 9) || !hp || hp >= max || g_ow.clock - seen[viewer][k].hit >= 120) continue;
    int x = (int16)GetSprXPos(k) - (int16)mirror_current_layer1_xpos + (spr_spriteid[k] == 0x28 ? 24 : spr_spriteid[k] == 0xBF ? 8 : 0);  // Big Boo and Mega Mole are wide.
    int y = (int16)GetSprYPos(k) - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y) - HeadRows(k);
    if (x < -200 || x > 456 || y < -32 || y > 256) continue;
    Fill(c, x, y - 6, 16, 4, Ink);
    Fill(c, x + 1, y - 5, IntMax(1, 14 * hp / max), 2, Rose);
  }
}

// What a friend has thrown onto Bowser's roof.
static void DrawFood(const Canvas *c) {
  for (int i = 0; OwArenaRoof() && i < kFoods; i++) {
    int x, y, item = OwArenaFood(i, &x, &y), left = g_ow.bosses[g_ow.arena - 1].shot[i].life;
    if (item && (left > 40 || left & 4))
      Icon(c, x - 8 - (int16)mirror_current_layer1_xpos, y - 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y), item, false);
  }
}

// The friend's words, or the boss's.
static void RoofHud(const Canvas *c, const OwBoss *b) {
  char text[60];
  if (b->state == kBossWipe) Banner(c, 60, "Leaving so soon?\nI'd just warmed up.", 0xffffffff);
  if (!OwArenaRoof() || b->state != kBossWalk || b->step < kFriendDoor || b->step >= kFriendLeaves) return;
  snprintf(text, sizeof(text), "%s:%s", kNpcNames[b->spot[kFriendWho] % 32],
           b->step < kFriendThrow + kFoodAir ? " Catch!" : b->phase == 1 ? "\nEat! Then hit him!" : "\nLast one! Make it count!");
  Banner(c, 30, text, Gold);
}

// Field controls use the last presented rectangles, including a lifted selection.
int OwHudMenuHit(int x, int y) {
  return menu_badge.w && OwHudOverlap(menu_badge, (OwHudRect){x, y, 1, 1});
}

int OwHudClick(int x, int y) {
  for (int i = 0; i < 3; i++)
    if (buttons[i].w && OwHudOverlap(buttons[i], (OwHudRect){x, y, 1, 1}))
      return i == 2 ? kPadMap : i ? kPadCraft : kPadInv;
  return OwBeltHit(mouse_belt, x, y) * kPadSlot;
}

static void Belt(const Canvas *c, int slot, int n, int seat) {
  const OwInv *v = &g_ow.inv[slot];
  int player = OwZonePlayer(slot);
  OwBelt b = OwBeltLayout(256 + 2 * c->offset, n, seat, v->selected);
  int span = (b.size + 1) * kOwHotbar - 1;
  bool top = n > 2 && seat < 2;
  if (g_ow.arena && n > 2 && !top) b.y += 3;  // The rooms' floors are low.
  int left = seat & 1 ? 256 + c->offset - 117 : 3 - c->offset;
  int y = n > 2 && !top ? b.y - 17 : 3;
  if (Claim((OwHudRect){left, y, 114, 14})) {
    Plate(c, left, y, 114, 14, false);
    char id[] = {'P', '1' + player, 0};
    Text(c, left + 4, y + 4, id, Mint);
    if (player == mouse_player) {
      menu_badge = (OwHudRect){left, y, 19, 14};
      Fill(c, left + 4, y + 11, 11, 1, Mint);
    }
    Hearts(c, left + 21, y + 4, g_ow.hp[slot].hp, OwHpMax(&g_ow.hp[slot]) / 2);
  }
  char text[48];
  int digits = snprintf(text, sizeof(text), "%u", (unsigned)g_ow.coins[slot]);
  int w = 17 + 6 * digits;
  int x = n == 1 || (seat & 1) ? 253 + c->offset - w : left;
  int cy = y + (n > 2 && !top ? -15 : 15);
  if (!g_ow.arena && Claim((OwHudRect){x, cy, w, 14})) {
    Plate(c, x, cy, w, 14, false);
    CoinIcon(c, x + 4, cy + 3);
    Text(c, x + 13, cy + 3, text, Gold);
  }
  OwHudRect bounds = {b.x, b.y - 2, span, b.size + 2};
  bool visible = Claim(bounds);
  if (visible) {
    if (player == mouse_player) mouse_belt = b;
    for (int i = 0; i < kOwHotbar; i++) {
      OwHudRect r = OwBeltCell(b, i);
      Plate(c, r.x, r.y, r.w, r.h, i == b.selected);
      int cell = i == b.selected ? OwHandSlot(v) : i;
      int item = v->item[cell], count = v->count[cell];
      if (cell >= kOwHotbar) Fill(c, r.x + 3, r.y + r.h - 2, r.w - 6, 1, Mint);
      if (!item || item > kOwItemIdMax) continue;
      int size = IntMin(16, r.w - 4);
      SizedIcon(c, r.x + (r.w - size) / 2, r.y + 2, item, size, false);
      if (count > 1) StackCount(c, r.x + r.w - 16, r.y + r.h - 16, count);
    }
    if (n > 1 && player == mouse_player && !g_ow.arena) {
      int bx = b.x, by = top ? b.y + b.size + 2 : b.y - 17;
      if (Label(c, bx, by, "PACK", Mint)) buttons[0] = (OwHudRect){bx, by, 34, 13};
    }
    if (n == 1 && !g_ow.arena) {
      bool pad = OwPromptOnPad(player);
      char pack[16];
      const char *labels[] = {Prompt(pack, player, kGamepadBtn_Y, "E", "PACK"), "C CRAFT"};
      for (int i = 0; i < (pad ? 1 : 2); i++) {
        int bw = Measure(labels[i]) + 10;
        int bx = i ? 254 + c->offset - bw : 2 - c->offset;
        int by = bw + 3 > b.x + c->offset ? b.y - 17 : b.y + 4;
        if (Label(c, bx, by, labels[i], Mint) && player == mouse_player)
          buttons[i] = (OwHudRect){bx, by, bw, 13};
      }
    }
  }
  static struct { int slot, item, frames; } last[kOwPlayers];
  int item = OwInvSelectedItem(v);
  if (last[player].slot != OwHandSlot(v) || last[player].item != item) {
    last[player].slot = OwHandSlot(v);
    last[player].item = item;
    last[player].frames = 90;
  }
  int row = top ? b.y + b.size + 2 : n > 2 ? cy - 15 : b.y - 17;
  int step = top ? 14 : -14;
  int center = b.x + span / 2;
  if (last[player].frames && last[player].frames-- && item && visible && !g_ow.arena) {
    const char *name = OwItem(item)->name;
    if (Label(c, center - (Measure(name) + 10) / 2, row, name, Gold)) row += step;
  }
  const OwMeal *m = &g_ow.farm.meals[player];
  int air = (OwWears(v, kOwItemReedMask) ? kBreathMask : kBreath) - g_ow.acts[slot].breath;
  const int timers[] = {m->eating, m->wait, m->mining, m->armor, m->frost, g_ow.acts[slot].breath ? IntMax(1, air) : 0};
  const char *names[] = {"EAT", "WAIT", "MINING", "ARMOR", "FROST", "AIR"};
  for (int i = 0; i < countof(timers); i++) {
    if (!timers[i]) continue;
    snprintf(text, sizeof(text), i == 5 && air <= 0 ? "NO AIR" : "%s %dS", names[i], (timers[i] + 59) / 60);
    int bx = n == 1 ? left : center - (Measure(text) + 10) / 2;
    if (n == 1 && g_ow.arena) {  // Beside the hearts, clear of the boss's bar.
      if (Label(c, left + 117, y, text, i == 5 && air < 300 ? Rose : Mint)) left += Measure(text) + 12;
    } else if (n == 1) {
      if (Label(c, bx, y + 15, text, i == 5 && air < 300 ? Rose : Mint)) y += 14;
    } else if (Label(c, bx, row, text, i == 5 && air < 300 ? Rose : Mint)) row += step;
  }
}

static void ClockPlate(const Canvas *c, int n) {
  char text[32];
  unsigned minutes = (g_ow.clock % kOwDayFrames * 1440 / kOwDayFrames + 360) % 1440;  // A day starts at six, night falls at 20:24.
  snprintf(text, sizeof(text), "DAY %u  %02u:%02u", (unsigned)(g_ow.clock / kOwDayFrames + 1), minutes / 60, minutes % 60);
  int w = Measure(text) + 20;
  int x = n == 1 ? 253 + c->offset - w : 128 - w / 2;
  for (int y = 3; y < 85; y += 15) {
    if (!Claim((OwHudRect){x, y, w, 14})) continue;
    Plate(c, x, y, w, 14, false);
    if (!pane_crop.w || hud_local == mouse_player) buttons[2] = (OwHudRect){x, y, w, 14};
    DayIcon(c, x + 4, y + 3);
    Text(c, x + 15, y + 3, text, Gold);
    break;
  }
}

static void OwSelectorDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p);
static void UseBadge(const Canvas *c, int width, int slot) {
  int player = OwZonePlayer(slot);
  const OwActs *a = &g_ow.acts[slot];
  OwUse t = OwUseTarget(slot);
  bool mouse = a->aimed == kOwAimPointer;
  if (!t.kind && !*SmwPlayerCtxByte(slot, &player_in_air_flag)) {
    const OwNpc *n = OwVillagerAt(slot, 0);
    if (n) t = (OwUse){kUseTalk, g_ow.town.left + OwTileOf(n->x + 8), n->floor - 2, 1, 2};
  }
  if (!t.kind || (t.kind == kUseFort && !OwFortBadgeVisible(t.x + t.w / 2, t.y + t.h - 1))) return;
  int sx = (t.x - g_ow.window_x0) * 16 - (int16)mirror_current_layer1_xpos;
  int sy = (t.y - g_ow.window_y0) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  int x, y, right, bottom;
  HudPosition(width, sx, sy, &x, &y);
  HudPosition(width, sx + 16 * t.w, sy + 16 * t.h, &right, &bottom);
  uint32_t color = t.locked ? Fog : Milk;
  for (int i = 0; i < 2; i++) {
    int xx = i ? right : x - 1, yy = i ? bottom : y - 1;
    Fill(c, xx, y, 1, 3, color);
    Fill(c, xx, bottom - 3, 1, 3, color);
    Fill(c, x, yy, 3, 1, color);
    Fill(c, right - 3, yy, 3, 1, color);
  }
  bool shift = !a->aimed && (t.kind == kUseDoor || t.kind == kUseStation);
  bool hint = mouse && (t.kind == kUseStation || t.kind == kUseBed || t.kind == kUseChest || t.kind == kUseLandmark);
  int w = shift ? 35 : t.locked ? 28 : hint ? 24 : 13;
  int bx = (x + right - w + 1) / 2, by = y - 16;
  Plate(c, bx, by, w, 13, false);
  if (mouse) {
    if (hint) Text(c, bx + 15, by + 3, "X", Milk);
    Fill(c, bx + 3, by + 3, 7, 7, Fog);
    Fill(c, bx + 3, by + 2, 3, 4, Rim);
    Fill(c, bx + 7, by + 2, 3, 4, Gold);
    Fill(c, bx + 6, by + 2, 1, 4, Ink);
  } else if (a->aimed == kOwAimStepped) {
    Text(c, bx + 2, by + 3, OwPadName(player, t.kind == kUseTalk ? kGamepadBtn_B : kGamepadBtn_X), Milk);
  } else {
    Text(c, bx + (shift ? 3 : 4), by + 3, shift ? "SHIFT" : t.kind == kUseTalk ? "R" : "V", Milk);
  }
  if (t.locked) {
    for (int j = 0; j < 9; j++)
      for (int i = j & 1; i < 9; i += 2) Fill(c, bx + 2 + i, by + 2 + j, 1, 1, Plum);
    KeyIcon(c, bx + 13, by + 4);
  }
}

static void OwNpcTagsDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count, int local);
static void OwVillageBannerDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count);

void OwHudDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count, int local) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2}, world = WorldCanvas(pixels, pitch, width, pixel_scale);
  DrawToLet(&world);
  DrawPlans(&world, NULL, first, count, local);
  DrawWells(&world);
  DrawSatchels(&world, &c, first, count);
  DrawCaps(&world);
  DrawJars(&world);
  DrawRings(&world);
  DrawBuried(&world);
  DrawBombs(&world);
  DrawIceBalls(&world);
  DrawSumoFire(&world);
  DrawYoshiMoods(&world);
  DrawEmotes(&world);
  DrawEnemyHealth(&world, OwZonePlayer(first));
  DrawLastLight(&world, first, count);
  DrawFood(&world);
  if (count > kOwPlayers)
    count = kOwPlayers;
  used = fixed = 0;
  hud_local = local;
  int viewer = local >= 0 ? local : g_ow_zones ? OwZoneLocalPlayer() : 0;
  mouse_player = pane_crop.w ? 0 : viewer;
  if (viewer == mouse_player) {
    g_hud_width = width;
    mouse_crop = pane_crop;
    menu_badge = (OwHudRect){0};
    mouse_belt = (OwBelt){0};
    memset(buttons, 0, sizeof(buttons));
    memset(kit_hits, 0, sizeof(kit_hits));
  }
  bool reading = g_ow.map.cursor[viewer].open;
  for (int i = first; i < first + count; i++)
    if (OwZonePlayer(i) == viewer && g_ow.inv[i].open) reading = true;
  compact = local < 0 && g_simultaneous_coop && g_simultaneous_players > 1;
  // Online has one local seat even when sharing a zone. Couch players keep
  // their global corners when another player leaves the visible zone.
  int locals = local < 0 && g_simultaneous_coop ? g_simultaneous_players : 1;
  for (int p = first; p < first + count && p < kOwPlayers; p++) {
    int x, y;
    HudPosition(width,
        (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 - (int16)mirror_current_layer1_xpos,
        (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y), &x, &y);
    occupied[used++] = (OwHudRect){x - 24, y - 32, 48, 64};
  }
  for (int p = first; p < first + count && p < kOwPlayers; p++)
    OwSelectorDraw(pixels, pitch, width, pixel_scale, p);
  fixed = used;  // Hearts, belts and banners keep their places, whoever walks behind them.
  for (int p = first; p < first + count && p < kOwPlayers; p++) {
    int player = OwZonePlayer(p);
    if (local >= 0 && player != local) continue;
    bool panel = g_ow.chests.menu[player].index || g_ow.well_menu[player].open ||
                 g_ow.dialogue.player[player].line || g_ow.acts[p].bed_question;
    if (panel && player == viewer) reading = true;
    if (!panel && !g_ow.inv[p].open && !g_ow.map.cursor[player].open) {
      Belt(&c, p, locals, local < 0 ? player : 0);
      if (!g_ow.arena && !g_ow.sleeping[player] && !g_ow.inv[p].quiet && !*SmwPlayerCtxByte(p, &player_current_state))
        UseBadge(&c, width, p);
    }
    DrawLoss(&c, player, p - first);
  }
  if (!g_ow.arena && (!reading || compact)) ClockPlate(&c, locals);
  int asleep, total;
  if (OwZonesAsleep(&asleep, &total)) {
    char line[32];
    // Ticket 276: the last one awake is told so (split screen shares one line).
    if (total - asleep == 1 && (local < 0 || !g_ow.sleeping[local])) snprintf(line, sizeof(line), "EVERYONE ELSE IS ASLEEP");
    else snprintf(line, sizeof(line), "%d OF %d ASLEEP", asleep, total);
    Banner(&c, 18, line, Gold);
  }
  DrawPlans(NULL, &c, first, count, local);
  for (int i = first; i < first + count && i < kOwPlayers; i++)
    if (pane_crop.w || !g_ow_zones || OwZonePlayer(i) == OwZoneLocalPlayer()) {
      BossHud(&c, OwBossShown(OwZonePlayer(i)));
      FortHud(&c, OwZonePlayer(i));
      uint32_t color;
      const char *note = OwYoshiNoteText(OwZonePlayer(i), &color);
      if (note) Banner(&c, 30, note, color);
      if (!note && OwInvSelectedItem(&g_ow.inv[i]) == kMatBanner && !g_ow.arena) {
        const char *why = OwTownRefusal(&g_ow.towns, g_ow.seed, g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(i, &player_xpos) + 8) / 16,
                                        g_ow.window_y0 + (*(uint16 *)SmwPlayerCtxByte(i, &player_ypos) + 24) / 16);
        if (why) Banner(&c, 30, why, Rose);
      }
      break;
    }
  if (!g_ow.arena) OwVillageBannerDraw(pixels, pitch, width, pixel_scale, first, count);
  for (int p = first; p < first + count && p < kOwPlayers; p++)  // After the words in the middle, which keep their places.
    if (local < 0 || OwZonePlayer(p) == local) Pickups(&c, p, locals, local < 0 ? OwZonePlayer(p) : 0);
  fixed = 0;
  OwNpcTagsDraw(pixels, pitch, width, pixel_scale, first, count, local);
  for (int k = 0; k < 12; k++) {
    const OwRaider *a = &g_ow.raider[k];
    if (a->member != 1 || spr_current_status[k] != 8) continue;
    int x = (int16)GetSprXPos(k) - (int16)mirror_current_layer1_xpos + 8;
    int y = (int16)GetSprYPos(k) - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y) - 18;
    if (a->banner) {
      int pole = x + (a->facing_left ? 9 : -10);
      Fill(&world, pole, y - 10, 2, 24, 0xff402020);
      Fill(&world, pole, y - 11, 2, 18, Gold);
      for (int i = 0; i < 10; i++)
        Fill(&world, pole + (a->facing_left ? 2 + i : -1 - i), y - 10 + i / 2, 1, 10 - i, 0xffed3030);
    }
    if (a->state == kRaidWarning || a->state == kRaidOpening) {
      Fill(&world, x - 4, y - 11, 9, 11, 0xff10141c);
      Text(&world, x - 2, y - 9, a->state == kRaidWarning ? "!" : "?", Gold);
    }
  }
  for (int i = first; i < first + count && i < kOwPlayers; i++) {
    int player = OwZonePlayer(i);
    if (local >= 0 && player != local) continue;
    PeoplePanel(&c, i, player, OwPackBounds(width, player, compact));
  }
  EndingPictures(&c, viewer);
  for (int p = first; p < first + count && p < kOwPlayers; p++) EmoteWheel(&c, width, p);
  const char *cam = OwCamText();
  if (cam) {  // SMW_OW_CAMTUNE: the live camera values, with lines showing the up/down thresholds.
    Fill(&c, 0, g_ow_cam.up, 6, 1, 0xff40ff40), Fill(&c, 0, g_ow_cam.down, 6, 1, 0xffff4040);
    Text(&c, 8, 8, cam, 0xffffffff);
  }
}

// Ticket 137: name tags above the heads of the villagers near the local player, "PIP - TRADER"
// on the dark plate, in the overlay pass after the world and before the HUD. Render only: reads
// g_ow.town and the camera, writes pixels; nothing enters the snapshot or the hash.
// Ticket 160: a feeling over a villager's head. 7x7: fear, anger, love, sorrow.
static void Emote(const Canvas *c, int x, int y, int emote) {
  static const struct { uint32_t color; uint8_t row[7]; } art[] = {
    [kEmoteFear] = {Gold, {0x1c, 0x1c, 0x1c, 0x08, 0x00, 0x1c, 0x1c}},
    [kEmoteAnger] = {0xffff4040, {0x36, 0x63, 0x41, 0x00, 0x41, 0x63, 0x36}},
    [kEmoteHeart] = {0xffff5878, {0x36, 0x7f, 0x7f, 0x7f, 0x3e, 0x1c, 0x08}},
    [kEmoteSad] = {0xff58a8ff, {0x08, 0x08, 0x1c, 0x3e, 0x3e, 0x3e, 0x1c}},
  };
  for (int pass = 0; pass < 2; pass++)
    for (int j = 0; j < 7; j++)
      for (int i = 0; i < 7; i++)
        if (art[emote].row[j] >> i & 1)
          Fill(c, x + i - !pass, y + j - !pass, pass ? 1 : 3, pass ? 1 : 3, pass ? art[emote].color : 0xff10141c);
}

static void OwNpcTagsDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count, int local) {
  const OwTown *town = &g_ow.town;
  if (!town->count)
    return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  unsigned tagged = 0;
  for (int i = first; i < first + count && i < kOwPlayers; i++) {
    int player = OwZonePlayer(i);
    if ((local >= 0 && player != local) || g_ow.dialogue.player[player].line) continue;
    const OwNpc *speaker = OwVillagerAt(i, 0);
    for (int k = 0; k < town->count; k++) {
      const OwNpc *a = &town->actors[k];
      if ((a->state == kNpcInside && a != speaker) || a->state == kNpcGone) continue;
      // The sprite's left and the floor line in window pixels, as SmwDrawTownLine draws them.
      int nx = (town->left - g_ow.window_x0) * 16 + a->x;
      int ny = (a->floor - g_ow.window_y0) * 16;
      bool near = a == speaker && !(tagged & (1u << k));
      // Ticket 235: "!" what they asked for is there, "?" they have a wish this player has not heard.
      const OwQuestEntry *wish = OwQuestFind(&g_ow.quests, player, town->left, a->home);
      const uint8_t *mark = wish ? QuestDone(wish, player, i, NULL, 0) ? kQuestBang : NULL :
                            g_ow.rules && a->id != kOwCaveTrader && !OwFolkTrust(player, a) ? kQuestAsk : NULL;
      if (mark) {
        int mx, my;
        HudPosition(width, nx - (int16)mirror_current_layer1_xpos + 8, ny - 32 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y), &mx, &my);
        QuestArt(&c, near || a->emote || a->hp < a->hp_max ? mx + 9 : mx - 4, my - 11, mark, mark == kQuestBang ? Gold : 0xffb8bcc8);  // Beside whatever else is over their head.
      }
      if (!near && !a->emote && a->hp == a->hp_max) continue;
      char tag[40];
      snprintf(tag, sizeof(tag), "%s - %s", kNpcNames[a->who % 32], kNpcRoleWords[a->role % kNpcRoles]);
      const OwFolk *f = OwFolkFind(&g_ow.folks, town->left, k);
      const OwStanding *s = OwStandingFind(&g_ow.folks, town->left);
      bool ouch = f && s && f->wound && g_ow.clock - f->hurt < 150 && g_ow.clock + 1 - s->warned[player] < 150 && !s->debt[player];
      if (ouch) strcpy(tag, "THAT HURT! STOP IT!");
      int tw = Measure(tag) + 10;
      int bx, by;
      HudPosition(width, nx - (int16)mirror_current_layer1_xpos + 8,
                       ny - 32 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y), &bx, &by);
      if (a->emote) Emote(&c, bx - 3, by - (near ? 22 : 10), a->emote);
      if (a->hp < a->hp_max && (near || !a->emote)) {
        Fill(&c, bx - 9, by - (near ? 14 : 5), 18, 3, 0xff10141c);
        Fill(&c, bx - 8, by - (near ? 13 : 4), (16 * a->hp + a->hp_max - 1) / a->hp_max, 1, 3 * a->hp > a->hp_max ? 0xff70d060 : 0xffff4040);
      }
      if (!near) continue;
      bx = IntMax(-c.offset, IntMin(256 + c.offset - tw, bx - tw / 2));
      for (int y = by - 32; y >= 0; y -= 4)
        if (Label(&c, bx, y, tag, ouch ? Rose : Milk)) {
          tagged |= 1u << k;
          break;
        }
    }
  }
}

// Ticket 138: the village-name banner. When a local player's column enters a
// village (or a cavern outpost in the deep band), "MOSSDALE" - or "OUTPOST:
// DEEPHOLLOW" - shows at the top of the screen for 180 frames: a dark box with
// light text, centred near the top, like the name tags above. Render only: the
// last-village value and the timer are file statics, so nothing enters g_ow,
// the snapshot or the hash (WORKFLOW rule 7). Each machine draws only its own
// player's banner: the loop skips the other players' slots as OwNpcTagsDraw does.
static struct { int32_t last_left; int frames; } kVillageBanner[kOwPlayers] = {
  { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 },
  { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 },
};

// Ticket 160: a death, a village that turns on this player, a peace. Read from the state, so nothing to keep.
static void VillageNews(const Canvas *c, int player, int tx) {
  const OwTown *town = &g_ow.town;
  int own = OwTownAt(&g_ow.towns, tx);
  if (own >= 0 && g_ow.towns.site[own].news && g_ow.clock % kOwDayFrames < 480) {
    const OwTownSite *s = &g_ow.towns.site[own];
    char news[32];
    snprintf(news, sizeof(news), s->news == kTownCame ? "%s MOVED IN!" : "%s LEFT TOWN.", kNpcNames[s->news_who % 32]);
    Banner(c, 60, news, s->news == kTownCame ? Mint : Rose);
  }
  // Ticket 238: somebody moved into the first village this morning.
  const OwSettle *in = &g_ow.settle;
  if (in->here && in->news && town->count && town->left == in->left && in->day == g_ow.clock / kOwDayFrames && g_ow.clock % kOwDayFrames < 480) {
    char news[32];
    snprintf(news, sizeof(news), "%s HAS MOVED IN", kNpcNames[town->actors[in->news - 1].who % 32]);
    for (char *p = news; *p; p++) *p = toupper((unsigned char)*p);
    Banner(c, 60, news, Mint);
  }
  for (int i = 0; i < kHauntMax; i++) {
    const OwHaunt *h = &g_ow.towns.haunts.rec[i];
    if (h->state == kHauntCleared && g_ow.clock - h->since < 240 && abs(tx - h->x) < 40) Banner(c, 46, "THE HOUSE IS QUIET AGAIN.", Mint);
  }
  if (!town->count || tx < town->left - 40 || tx > town->right + 40) return;
  char place[24], text[48] = "";
  uint32_t color = 0xffffffff;
  OwVillageName(g_ow.seed, town->left, place);
  unsigned phase = g_ow.clock % kOwDayFrames;
  bool dusk = phase >= kRaidDusk;
  if (phase < 180 || (dusk && phase < kRaidDusk + 180)) {
    unsigned day = g_ow.clock / kOwDayFrames;
    const OwRaid *r = OwRaidFind(&g_ow.raids, town->left, day + dusk);
    if (r) {
      bool lost = false;
      for (int i = 0; i < town->count; i++) {
        const OwFolk *f = OwFolkFind(&g_ow.folks, town->left, i);
        if (f && f->died && day * kOwDayFrames - f->died < kOwDayFrames - kRaidDusk)
          lost = true;
      }
      char lines[80];
      snprintf(lines, sizeof(lines), dusk ? "RAID TONIGHT!\n%s RINGS THE BELL." :
               r->survivors ? "%s WAS OVERRUN.\nDOORS STAY SHUT TODAY." :
               lost ? "%s STANDS.\nNOT EVERYONE DOES." : "%s STANDS!\nNOBODY WAS LOST.", place);
      Banner(c, 21, lines, Gold);
    }
  }
  if (dusk && phase >= kRaidDusk + 180) {
    const OwRaid *r = OwRaidFind(&g_ow.raids, town->left, g_ow.clock / kOwDayFrames + 1);
    if (r && r->survivors) {
      snprintf(text, sizeof(text), "RAID  %d LEFT  %uS", __builtin_popcount(r->survivors), (kOwDayFrames - phase + 59) / 60);
      Banner(c, 18, text, Rose);
      text[0] = 0;
    }
  }
  const OwStanding *s = OwStandingFind(&g_ow.folks, town->left);
  if (s && s->since[player] && g_ow.clock + 1 - s->since[player] < 180) {
    snprintf(text, sizeof(text), s->debt[player] ? "%s TURNS ON YOU!" : "PEACE WITH %s", place);
    color = s->debt[player] ? 0xffff8080 : Mint;
  }
  for (int i = 0; i < town->count; i++) {
    const OwFolk *f = OwFolkFind(&g_ow.folks, town->left, i);
    if (f && f->died && g_ow.clock + 1 - f->died < 240)
      snprintf(text, sizeof(text), "%s IS GONE.", kNpcNames[town->actors[i].who % 32]), color = 0xffffffff;
  }
  if (!text[0]) return;
  Banner(c, 46, text, color);
}

static void OwVillageBannerDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  for (int i = first; i < first + count && i < kOwPlayers; i++) {
    int player = OwZonePlayer(i);
    if (!pane_crop.w && g_ow_zones && player != OwZoneLocalPlayer()) continue;
    // The player's world tile column and row, as OwInvUiDraw reads them.
    int tx = g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(i, &player_xpos) + 8) / 16;
    int ty = g_ow.window_y0 + (*(uint16 *)SmwPlayerCtxByte(i, &player_ypos) + 16) / 16;
    if (i == first || g_ow_zones) VillageNews(&c, player, tx);
    OwVillage v = OwVillageAt(g_ow.seed, tx);
    OwVillage o = OwOutpostAt(g_ow.seed, tx);
    // Outposts sit in the deep band (row 192 and below, where the world chunks
    // place them) and villages at the surface (row 152 and above), so depth
    // tells the two apart where one column carries both.
    int32_t left = INT32_MIN;
    bool outpost = false;
    if (ty >= 192 && o.count) {
      left = o.left;
      outpost = true;
    } else if (v.count && ty < 192)  // Not in the castle under it.
      left = v.left;
    else if (ty < 192 && OwTownAt(&g_ow.towns, tx) >= 0)
      left = g_ow.towns.site[OwTownAt(&g_ow.towns, tx)].x - kTownReach;
    if (left != kVillageBanner[player].last_left) {
      kVillageBanner[player].last_left = left;
      if (left != INT32_MIN)
        kVillageBanner[player].frames = 180;
    }
    if (!kVillageBanner[player].frames || kVillageBanner[player].last_left == INT32_MIN)
      continue;  // The timer ran out, or the player left the village: the banner ends with them.
    kVillageBanner[player].frames--;
    char text[24];
    if (outpost)
      strcpy(text, "OUTPOST: ");
    else
      text[0] = 0;
    OwVillageName(g_ow.seed, kVillageBanner[player].last_left, text + strlen(text));
    if (i == first || g_ow_zones) Banner(&c, 18, text, Gold);
  }
}

// Ticket 039: the same colors at 40 % brightness, and Icon drawn with them, for crafting
// rows that cannot be made yet (the row is dimmed).
static uint32_t DimColor(uint32_t col) {
  return 0xff000000u | (uint32_t)(((col >> 16) & 0xff) * 40 / 100) << 16 |
         (uint32_t)(((col >> 8) & 0xff) * 40 / 100) << 8 | (uint32_t)((col & 0xff) * 40 / 100);
}

static void CraftPanel(const Canvas *c, int slot, int player, OwHudRect b) {
  OwInv view = g_ow.inv[slot];
  bool small = b.w == 128;
  char prev[16], next[16], make[16];
  int x = b.x + (small ? 4 : 8), y = b.y + (small ? 16 : 27);
  int stations = OwActiveStationMask(slot);
  uint8_t list[256];
  int row = 0, n = OwPackList(&view, list, &row), start = row / kPackRows * kPackRows;
  int hover = player == mouse_player ? OwInputHover() : 0;
  for (int i = start; i < n && i < start + kPackRows; i++)
    if (hover == list[i] + 1) view.rcursor = list[i];
  const OwRecipe *r = &kOwRecipes[view.rcursor];
  char text[48];
  if (!small) {
    Plate(c, x, y, 102, 106, false);
    const char *name = OwStationName(r->station);
    Text(c, x + (102 - Measure(name)) / 2, y + 7, name, Gold);
    SizedIcon(c, x + 27, y + 21, r->out, 48, false);
    name = OwItem(r->out)->name;
    Text(c, x + (102 - Measure(name)) / 2, y + 77, name, Milk);
    snprintf(text, sizeof(text), "MAKES %d", r->out_count);
    Text(c, x + (102 - Measure(text)) / 2, y + 91, text, Mint);
    for (int i = start; i < n && i < start + kPackRows; i++) {
      int id = list[i], yy = y + (i - start) * 18;
      const OwRecipe *out = &kOwRecipes[id];
      OwInv test = view;
      bool ready = !OwHeartLimit(&view, out->out, OwHpMax(&g_ow.hp[slot])) && OwCraft(&test, out, stations);
      bool focus = id == view.rcursor;
      OwHudRect box = {x + 106, yy, 126, 16};
      if (player == mouse_player) kit_hits[id + 1] = box;
      Fill(c, box.x, yy, box.w, 16, focus ? Gold : Ink);
      SizedIcon(c, box.x + 10, yy, out->out, 16, false);
      snprintf(text, sizeof(text), "%s X%d", OwItem(out->out)->name, out->out_count);
      Text(c, box.x + 28, yy + 4, text, focus ? Ink : ready ? Milk : Fog);
      Text(c, box.x + 2, yy + 4, focus ? ">" : ready ? "" : "X", focus ? Ink : Rose);
    }
    y += 110;
  } else {
    snprintf(text, sizeof(text), "%s X%d", OwItem(r->out)->name, r->out_count);
    Text(c, x, y, text, Gold);
    Text(c, x, y + 10, OwStationName(r->station), Fog);
    y += 21;
  }
  int missing = 0;
  for (int i = 0; i < 3 && r->in[i]; i++) {
    int have = OwInvCount(&view, r->in[i]), need = r->in_count[i];
    if (!missing && have < need) missing = r->in[i];
    snprintf(text, sizeof(text), "%s %d/%d", OwItem(r->in[i])->name, have, need);
    Text(c, x, y + i * 10, text, have < need ? Rose : Milk);
  }
  snprintf(text, sizeof(text), "IN PACK %d", OwInvCount(&view, r->out));
  Text(c, x + (small ? 0 : 146), y + (small ? 30 : 0), text, Milk);
  const CraftNotice *made = &crafts[player];
  uint32_t age = g_ow.clock - made->clock;
  bool success = made->recipe == view.rcursor + 1 && age < 60;
  const char *need = r->station && !(stations & (1 << r->station)) ? OwStationName(r->station) :
                     missing ? OwItem(missing)->name : NULL;
  const char *reason = NULL;
  bool capped = OwHeartLimit(&view, r->out, OwHpMax(&g_ow.hp[slot]));
  if (capped) reason = small ? "ONLY DUNGEONS" : "ONLY DUNGEONS HOLD MORE";
  else if (need) {
    snprintf(text, sizeof(text), "NEED %s", need);
    reason = text;
  } else if (!OwCraft(&view, r, stations)) reason = "PACK FULL";
  int line = y + (small ? 42 : 32);
  if (success) {
    Fill(c, x, line + 3, 5, 1, Mint);
    Fill(c, x + 2, line + 1, 1, 5, Mint);
    snprintf(text, sizeof(text), "%d %s", r->out_count, OwItem(r->out)->name);
    Text(c, x + 6, line, text, Mint);
  } else Text(c, x, line, reason ? reason : "READY", reason ? Rose : Mint);
  if (capped && small && !success) Text(c, x, line + 9, "HOLD MORE", Rose);
  if (!small) {
    snprintf(text, sizeof(text), "PAGE %d/%d", start / kPackRows + 1, (n + kPackRows - 1) / kPackRows);
    Text(c, x + 146, y + 14, text, Fog);
    Text(c, x + 146, line, "< > PAGE", Fog);
  } else {
    snprintf(text, sizeof(text), "%d/%d", row + 1, n);
    Text(c, x + 120 - Measure(text), y + 30, text, Fog);
  }
  if (success) {
    // A copy springs out of the row and lands beside the receipt.
    int from = b.y + (small ? 16 : 27 + (row - start) * 18);
    int to = line - 5;
    int xx = x + (small ? 101 : 116);
    int t = age < 30 ? age : 30;
    int yy = from + (to - from) * t * t / 900 - t * (30 - t) / 10;
    SizedIcon(c, xx, yy, r->out, 16, false);
  }
  y = b.y + b.h - (small ? 17 : 24);
  int w = small ? 32 : 68, h = small ? 13 : 16;
  x = KitButton(c, player, small ? kPackUp : kPackPrev, (OwHudRect){x,y,w,h}, small ? "<" : Prompt(prev, player, kGamepadBtn_L2, "PGUP", "PREV"), false);
  x = KitButton(c, player, small ? kPackDown : kPackNext, (OwHudRect){x,y,w,h}, small ? ">" : Prompt(next, player, kGamepadBtn_R2, "PGDN", "NEXT"), false);
  KitButton(c, player, kPackMove, (OwHudRect){x,y,small ? 52 : 92,h}, small ? "MAKE" : Prompt(make, player, kGamepadBtn_B, "ENTER", "MAKE"), false);
}

void OwInvUiDraw(uint8_t *pixels, int pitch, int width, int scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  int player = OwZonePlayer(p);
  if (!v->open || (hud_local >= 0 && player != hud_local)) return;
  Canvas canvas = {pixels, pitch, scale, (width - 256) / 2};
  const Canvas *c = &canvas;
  OwHudRect b = OwPackBounds(width, player, compact);
  KitHeader(c, player, b, v->page, v->page ? kOwRecipes[v->rcursor].station : 0);
  if (v->page) {
    CraftPanel(c, p, player, b);
    return;
  }
  const OwPack *pack = &g_ow.acts[p].pack;
  int hover = player == mouse_player ? OwInputHover() : 0;
  int focus = hover && hover <= kOwSlots + kOwGearCells ? hover - 1 : v->cursor;
  const char *labels[] = {"POWER", "HELM", "VEST", "ACC 1", "ACC 2"};
  for (int i = 0; i < kOwSlots + kOwGearCells; i++) {
    OwHudRect r = OwPackCell(b, i);
    if (player == mouse_player) kit_hits[i + 1] = r;
    Plate(c, r.x, r.y, r.w, r.h, i == focus);
    if (i == OwHandSlot(v) || (pack->amount && i == pack->source))
      Fill(c, r.x + 2, r.y + r.h - 2, r.w - 4, 1, i == OwHandSlot(v) ? Gold : Mint);
    int id = OwPackItem(v, i), count = i < kOwSlots ? v->count[i] : !!id;
    if (i >= kOwSlots && !compact) Text(c, r.x + 19, r.y + 5, labels[i - kOwSlots], Milk);
    if (!id) continue;
    int size = compact ? 8 : i >= kOwSlots ? 14 : 16;
    SizedIcon(c, r.x + (i >= kOwSlots ? 2 : (r.w - size) / 2), r.y + (compact ? 1 : 2), id, size, false);
    if (count > 1 && !compact) StackCount(c, r.x + r.w - 16, r.y + r.h - 16, count);
  }
  char text[64];
  int x = b.x + (compact ? 4 : 8), y = b.y + (compact ? 72 : 119);
  int id = OwPackItem(v, focus);
  const OwItemDef *item = OwItem(id);
  const char *name = id ? item->name : focus >= kOwSlots ? labels[focus - kOwSlots] : "EMPTY";
  if (id) snprintf(text, sizeof(text), "%s X%d", name, focus < kOwSlots ? v->count[focus] : 1);
  else snprintf(text, sizeof(text), "%s", name);
  Text(c, x, y, text, Gold);
  if (!compact) {
    if (!id) snprintf(text, sizeof(text), "DEF %d", OwArmor(v));
    else if (item->tool.damage) snprintf(text, sizeof(text), "DMG %d RANGE %d", item->tool.damage, item->tool.reach);
    else snprintf(text, sizeof(text), "STACK %d  DEF %d", item->max_stack, OwArmor(v));
    Text(c, x + 118, y, text, Milk);
    GoalText(text, sizeof(text), player);
    Text(c, x, y + 18, text, Mint);
    for (int i = 0; i < kOwKeyCount; i++)
      Icon(c, x + 118 + i * 16, y + 14, kOwItemKey1 + i, !OwStoryHasKey(player, i + 1));
  }
  if (compact && !pack->amount) {
    int fort = OwStoryNextFort(g_ow.story.beaten);
    if (fort) snprintf(text, sizeof(text), "FORT %d", fort);
    else snprintf(text, sizeof(text), "%s", g_ow.story.bowser_beaten ? "LIVE WELL" : "CASTLE");
    Text(c, x, y + 10, text, Mint);
  }
  if (pack->amount) {
    snprintf(text, sizeof(text), "%s %d %s", pack->splitting ? "SPLIT" : "MOVE", pack->amount, compact ? "" : OwItem(pack->item)->name);
    Text(c, x, y + (compact ? 10 : 37), text, Mint);
  }
  int hold_slot = pack->amount ? pack->source : focus;
  if (!compact && hold_slot < kOwSlots && v->item[hold_slot]) {
    char hold[16];
    Text(c, x + 150, y + 37, Prompt(hold, player, kGamepadBtn_A, "E", "HOLD"), Gold);
  }
  char move[16], split[16], quick[16];
  y = b.y + b.h - (compact ? 17 : 24);
  int h = compact ? 13 : 16;
  if (pack->splitting) {
    const char *names[] = {"<", ">", "ONE", "HALF", "OK"};
    for (int i = 0; i < 5; i++)
      x = KitButton(c, player, i == 4 ? kPackMove : kPackLess + i,
                    (OwHudRect){x,y,compact ? (i < 2 ? 15 : 27) : 44,h}, names[i], false);
  } else {
    int w = compact ? 38 : 76;
    x = KitButton(c, player, kPackMove, (OwHudRect){x,y,w,h}, compact ? "MOVE" : Prompt(move, player, kGamepadBtn_B, "ENTER", "MOVE"), false);
    x = KitButton(c, player, kPackSplit, (OwHudRect){x,y,w,h}, compact ? "SPLIT" : Prompt(split, player, kGamepadBtn_Y, "X", "SPLIT"), false);
    KitButton(c, player, kPackQuick, (OwHudRect){x,y,w,h}, compact ? "QUICK" : Prompt(quick, player, kGamepadBtn_X, "Q", "QUICK"), false);
  }
}

// The level table index of window tile (tx, ty), or -1 outside the world: the dig code's AimTile.
static int SelTile(int tx, int ty) {
  if (!OwDigAllowed(g_ow.window_x0, tx, ty))
    return -1;
  return (tx >> 4) * 0x1b0 + ty * 16 + (tx & 15);
}

// True when the table entry is solid: anything but the blank tile 0x25, as in the dig code's AimSolid.
static bool SelSolid(int o) {
  return o >= 0 && (blocks_map16_table_lo[o] != 0x25 || blocks_map16_table_hi[o] != 0) &&
         !OwLiquid(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8));
}

static void OwSelectorDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  if (v->open || g_ow.dialogue.player[OwZonePlayer(p)].line || !SmwCoopPlayerAlive(p) || *SmwPlayerCtxByte(p, &player_current_state) == 9)
    return;  // The inventory screen is open, or the player is bubbled or dying.
  Canvas world = WorldCanvas(pixels, pitch, width, pixel_scale);
  DrawFortKey(&world, p);
  DrawThrows(&world, p);
  if (OwToolSwingActive(p)) {
    const OwSwing *swing = &g_ow.swing[p];
    const OwItemDef *item = OwItem(swing->item);
    int last = item->tool.swing_frames - 1;
    OwToolRect box = OwToolHitBox(p);
    int dir = (swing->side ? swing->side == 2 : *SmwPlayerCtxByte(p, &player_facing_direction) & 1) ? 1 : -1;
    int x = box.x + (dir < 0 ? box.w : 0) - (int16)mirror_current_layer1_xpos;
    int y = box.y + box.h / 2 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    HeldTool(&world, swing->item, x, y, dir, (float)(last + 1 - swing->left) / last);
  }
  int tx, ty;
  bool reachable = OwPlaceTarget(p, &tx, &ty);
  int o = SelTile(tx, ty), item = OwInvSelectedItem(v);
  bool solid = SelSolid(o);
  bool station = OwStationOf(item) != 0;
  bool refused = !reachable || o < 0 || !OwEditAllowed(p, tx, ty);
  bool wall = !refused && OwWallComesOff(p, tx, ty);
  if (!refused && station) {
    refused = !OwStationFits(p, tx, ty);
    solid = false;
  } else if (!refused && OwWallFits(p, tx, ty)) solid = false, wall = true;
  else if (wall) solid = true;
  if (wall) {
  } else if (!refused && solid) {
    refused = OwMineFrames(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8), item) < 0;
  } else if (!refused && OwItem(item)->tool.kind != kToolBomb && item != kOwItemBounceCap && item != kOwItemCloudJar) {
    refused = !OwItemIsBlock(item) || OwIsNoBuild(g_ow.window_x0 + tx, g_ow.window_y0 + ty) || !OwPlaceSupported(tx, ty, item);
  }
  // A controller's selector always shows where it is, dim where it can do nothing.
  if (refused && (o < 0 || g_ow.arena || (g_ow.acts[p].aimed != kOwAimStepped && !(reachable && station)))) return;
  int cells = 1 << 4, slowest;
  if (solid && !wall && !refused)
    cells = OwMineCells(p, tx, ty, g_ow.mine_left[p] ? g_ow.mine_total[p] * 4 / 3 : 0xffff, &slowest);
  int bottom = 0, middle = 0;
  // The tile's screen position: world pixels minus the layer 1 scroll the frame was drawn with. The NMI copies
  // the mirror variables to BG1HOFS/BG1VOFS after the mode body and before the draw, so they are exactly this
  // frame's camera (and the shake offsets BG1VOFS, exactly as it offsets the frame).
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  for (int i = 0; i < 9; i++) {
    if (!(cells >> i & 1)) continue;
    int sx = (tx + i % 3 - 1) * 16 - (int16)mirror_current_layer1_xpos;  // Review 042: tx and the scroll are both window-relative.
    int sy = (ty + i / 3 - 1) * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    // The world is drawn zoomed; this is not.
    int x0, y0, x1, y1;
    HudPosition(width, sx, sy, &x0, &y0);
    HudPosition(width, sx + 16, sy + 16, &x1, &y1);
    if (i == 4) middle = (x0 + x1) / 2;
    bottom = IntMax(bottom, y1);
    occupied[used++] = (OwHudRect){x0, y0, x1 - x0, y1 - y0};
    if (!solid && !refused) {
      int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
      Fill(&c, cx - 4, cy - 4, 9, 9, Ink);
      for (int d = -3; d <= 3; d++) {
        Fill(&c, cx + d, cy, 1, 1, Mint);
        Fill(&c, cx, cy + d, 1, 1, Mint);
      }
    } else {
      int len = IntMin(5, (x1 - x0) / 2 - 1);
      uint32_t color = refused ? 0xff8088a0 : g_ow.mine_left[p] ? Gold : Milk;
      for (int k = 0; k < 4; k++) {
        int x = k & 1 ? x1 - 2 : x0 + 1, y = k & 2 ? y1 - 2 : y0 + 1;
        int left = k & 1 ? x - len + 1 : x, top = k & 2 ? y - len + 1 : y;
        Fill(&c, left - 1, y - 1, len + 2, 3, Ink);
        Fill(&c, x - 1, top - 1, 3, len + 2, Ink);
        Fill(&c, left, y, len, 1, color);
        Fill(&c, x, top, 1, len, color);
      }
    }
  }
  if (solid && g_ow.mine_left[p] && g_ow.mine_total[p]) {
    int done = g_ow.mine_total[p] - g_ow.mine_left[p];
    occupied[used++] = (OwHudRect){middle - 13, bottom, 26, 6};
    Fill(&c, middle - 13, bottom, 26, 6, Ink);
    Fill(&c, middle - 12, bottom + 1, 24, 4, Rim);
    Fill(&c, middle - 12, bottom + 1, done * 24 / g_ow.mine_total[p], 4, Gold);
  }
}
