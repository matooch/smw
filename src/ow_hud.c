// Open-world hotbar HUD (ticket 016). Not part of the ROM-free unit tests: it uses the menu's font and g_ow.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_hud.h"
#include "ow_edit.h"
#include "ow_cam.h"
#include "ow_aim.h"
#include "ow_edit.h"
#include "ow_craft.h"
#include "ow_clock.h"
#include "ow_hp.h"
#include "ow_inv.h"
#include "ow_trade.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "smw_rtl.h"
#include "variables.h"

const uint8_t *GameMenuGlyph(unsigned char ch);  // game_menu.c: 5 columns, bit n = row n.

enum { kCell = 14, kIcon = 12, kBarW = 8 * kCell };
typedef struct Canvas { uint8_t *pixels; int pitch, scale, offset; } Canvas;

static void Fill(const Canvas *c, int x, int y, int w, int h, uint32_t color) {
  x = (x + c->offset) * c->scale, y *= c->scale, w *= c->scale, h *= c->scale;
  for (int row = 0; row < h; row++) {
    uint32_t *out = (uint32_t *)(c->pixels + (y + row) * c->pitch) + x;
    for (int col = 0; col < w; col++)
      out[col] = color;
  }
}

static void Text(const Canvas *c, int x, int y, const char *text, uint32_t color) {
  for (const char *p = text; *p; p++, x += 6) {
    const uint8_t *g = GameMenuGlyph((unsigned char)*p);
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] & (1 << row))
          Fill(c, x + col, y + row, 1, 1, color);
  }
}

static void Number(const Canvas *c, int x, int y, int n, uint32_t color) {
  char text[4];
  snprintf(text, sizeof(text), "%d", n);
  Text(c, x, y, text, color);
}

// Original icons (ticket 029; ticket 036): blocks and other flat items are a square in the
// registry's body/edge colors (air draws nothing); power-up items are simple pictures from
// Fill - no ROM art.
static uint32_t DimColor(uint32_t col);

// Original silver chevron, shared between the icon and the spinning projectile.
static void Boomerang(const Canvas *c, int x, int y, int phase, bool dim) {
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
           1, 1, dim ? DimColor(color) : color);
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
static void BombArt(const Canvas *c, int x, int y, bool flash, bool dim) {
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
          v == 's' ? 0xffffce30 : v == 'f' ? 0xffb26424 : flash ? 0xffff4832 : OwItem(kOwItemBomb)->body;
      Fill(c, x + i, y + j, 1, 1, dim ? DimColor(color) : color);
    }
}

static void DrawBombs(const Canvas *c) {
  for (int p = 0; p < (g_simultaneous_coop ? OwZoneSlots() : 1); p++)
    for (int i = 0; i < kBombSlots; i++) {
      const OwBomb *b = &g_ow.bombs[p].lit[i];
      if (b->fuse <= 1) continue;
      int x = (b->x - g_ow.window_x0) * 16 + 2 - (int16)mirror_current_layer1_xpos;
      int y = (b->y - g_ow.window_y0) * 16 + 2 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
      if (x >= -c->offset && x <= 244 + c->offset && y >= 0 && y <= 212)
        BombArt(c, x, y, (b->fuse / (b->fuse > 60 ? 12 : 4)) & 1, false);
    }
}

static void DrawThrows(const Canvas *c, int p) {
  const OwThrows *t = &g_ow.throws[p];
  for (int i = 0; i < 2; i++) {
    const OwFlight *f = i ? &t->boomerang : &t->hammer;
    if (!f->dir)
      continue;
    int x = (int32_t)(f->x - (uint32_t)g_ow.window_x0 * 16) - (int16)mirror_current_layer1_xpos;
    int y = f->y - g_ow.window_y0 * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    if (x < 8 - c->offset || x > 248 + c->offset || y < 8 || y > 216)
      continue;
    int phase = (g_ow.clock / 4) & 3;
    if (i)
      Boomerang(c, x - 6, y - 6, phase, false);
    else
      Hammer(c, x - 8, y - 8, phase);
  }
}

// Original pixel art shared by the hotbar, crafting page and held tools.
// The head moves from above the hand to below it, mirrored for left-facing players.
static void ToolArt(const Canvas *c, const OwItemDef *item, int x, int y, int dir, int dx, int dy, bool dim) {
  static const char heads[][8][9] = {
    [kDigPick]   = {"####....", ".#++#...", "..#*+#..", "...#++#.", "....#+#.", ".....#+#", "......##", ".......#"},
    [kDigShovel] = {"....####", "..##**+#", ".#++*++#", ".#+++++#", "..#+++#.", "...#++#.", "....##..", "........"},
    [kDigAxe]    = {"...##...", "..#++#..", ".#++#.#.", "..#+++#.", "...#+++#", "...#++*#", "..#++*#.", "..####.."},
  };
  uint32_t colors[] = {0xff482718, 0xffdc9144, item->edge, item->body, 0xfffffadc};
  if (dim)
    for (int i = 0; i < 5; i++)
      colors[i] = DimColor(colors[i]);
  if (item == OwItem(kOwItemBomb)) {
    BombArt(c, x - 1, y - 10, false, dim);
    return;
  }
  if (item == OwItem(kOwItemBoomerang)) {
    Boomerang(c, x - 1, y - 10, 0, dim);
    return;
  }
  if (item == OwItem(kOwItemHammer)) {
    Fill(c, x + 3, y - 7, 3, 9, colors[0]);
    Fill(c, x + 4, y - 6, 1, 7, colors[1]);
    Fill(c, x, y - 10, 10, 6, colors[2]);
    Fill(c, x + 1, y - 9, 8, 4, colors[3]);
    Fill(c, x + 1, y - 9, 7, 1, colors[4]);
    return;
  }
  int steps = IntMax(dx, abs(dy));
  if (item->tool.kind == kToolMelee) {
    // Short grip, brass crossguard and a tapered blade along the swing vector.
    int guard = steps / 3;
    for (int i = 0; i <= steps + 2; i++) {
      int sx = x + dir * (i * dx / steps), sy = y + i * dy / steps;
      int radius = i < guard || i >= steps ? 1 : 2;
      Fill(c, sx - radius, sy - radius, 2 * radius + 1, 2 * radius + 1, colors[i < guard ? 0 : 2]);
    }
    for (int i = guard + 1; i <= steps + 1; i++) {
      int sx = x + dir * (i * dx / steps), sy = y + i * dy / steps;
      if (i < steps)
        Fill(c, sx - 1, sy - 1, 3, 3, colors[3]);
      Fill(c, sx, sy, 1, 1, colors[4]);
    }
    for (int j = -3; j <= 3; j++)
      Fill(c, x + dir * ((guard * dx - j * dy) / steps), y + (guard * dy + j * dx) / steps,
           2, 2, colors[1]);
    return;
  }
  for (int i = 0; i <= steps; i++) {
    int sx = x + dir * (i * dx / steps), sy = y + i * dy / steps;
    Fill(c, sx - 1, sy - 1, 3, 3, colors[0]);
    Fill(c, sx, sy, 2, 1, colors[1]);
  }
  for (int r = 0; r < 8; r++)
    for (int col = 0; col < 8; col++) {
      char ch = heads[item->tool.dig_kind][r][col];
      if (ch != '.')
        Fill(c, x + dir * (dx + col - 3), y + dy + r - 4, 1, 1,
             colors[ch == '#' ? 2 : ch == '+' ? 3 : 4]);
    }
}

// Temporary original inventory marks. Share silhouettes across tiers.
static bool ItemMark(const Canvas *c, int x, int y, int id, bool dim) {
  const OwItemDef *d = OwItem(id);
  if (id < 71 && id != 23 && id != 31 && (id < 52 || id > 57)) return false;
  uint32_t body = dim ? DimColor(d->body) : d->body;
  uint32_t edge = dim ? DimColor(d->edge) : d->edge;
  if (d->kind == kKindHelm) {
    Fill(c, x + 1, y + 3, 10, 8, edge);
    Fill(c, x + 2, y + 2, 8, 4, body);
    Fill(c, x + 2, y + 6, 2, 4, body);
    Fill(c, x + 8, y + 6, 2, 4, body);
  } else if (d->kind == kKindVest) {
    Fill(c, x + 2, y + 2, 8, 9, edge);
    Fill(c, x + 3, y + 4, 6, 6, body);
    Fill(c, x, y + 1, 4, 4, body);
    Fill(c, x + 8, y + 1, 4, 4, body);
  } else {
    Fill(c, x, y + 1, 12, 10, edge);
    Fill(c, x + 1, y + 2, 10, 8, body);
    Text(c, x + 4, y + 3, (char[]){d->name[0], 0}, edge);
  }
  return true;
}

static void Icon(const Canvas *c, int x, int y, int item) {
  switch (item) {
    case kOwItemMushroom:  // Red cap over a white stalk.
      Fill(c, x + 1, y, kIcon - 2, 6, 0xffd82800);
      Fill(c, x + 3, y + 6, 6, kIcon - 6, 0xffffffff);
      return;
    case kOwItemCape:  // Yellow, wide at the bottom.
      Fill(c, x + 4, y, 4, 3, 0xffffd800);
      Fill(c, x + 2, y + 3, 8, 4, 0xffffd800);
      Fill(c, x, y + 7, kIcon, 5, 0xffffd800);
      return;
    case kOwItemFlower:  // Orange bloom on a green stalk.
      Fill(c, x + 2, y, 8, 6, 0xffff8c00);
      Fill(c, x + 5, y + 6, 2, kIcon - 6, 0xff5fb83c);
      return;
    default:
      break;
  }
  const OwItemDef *def = OwItem(item);
  if (def->kind == kKindTool) {
    ToolArt(c, def, x + 1, y + 10, 1, 6, -6, false);
    return;
  }
  if (def->kind == kKindNone || ItemMark(c, x, y, item, false))
    return;
  Fill(c, x, y, kIcon, kIcon, def->edge);
  Fill(c, x + 1, y + 1, kIcon - 2, kIcon - 2, def->body);
  if (item == kOwGrass)
    Fill(c, x + 1, y + 6, kIcon - 2, kIcon - 7, OwItem(kOwDirt)->body);  // Grass on a dirt body.
}

// Ticket 028: HP hearts above the hotbar. Original pixel art from rectangles: a 7x6 heart,
// 2 HP per heart (kOwMaxHp / 2 = 10 hearts): full red, half = left half red, empty dark.
enum { kHeartW = 7, kHeartH = 6, kHeartGap = 4 };
static const uint32_t kHeartFull = 0xffd82800, kHeartEmpty = 0xff404048;

static void Heart(const Canvas *c, int x, int y, uint32_t color) {
  Fill(c, x + 1, y, 2, 1, color);
  Fill(c, x + 4, y, 2, 1, color);
  Fill(c, x, y + 1, kHeartW, 2, color);
  Fill(c, x + 1, y + 3, 5, 1, color);
  Fill(c, x + 2, y + 4, 3, 1, color);
  Fill(c, x + 3, y + 5, 1, 1, color);
}

// The dark heart with its left half red (columns 0-3 of the shape).
static void HeartHalf(const Canvas *c, int x, int y) {
  Heart(c, x, y, kHeartEmpty);
  Fill(c, x + 1, y, 2, 1, kHeartFull);
  Fill(c, x, y + 1, 4, 2, kHeartFull);
  Fill(c, x + 1, y + 3, 3, 1, kHeartFull);
  Fill(c, x + 2, y + 4, 2, 1, kHeartFull);
  Fill(c, x + 3, y + 5, 1, 1, kHeartFull);
}

// Ticket 049: the day/night icon left of the hearts - original pixel art from Fill, like the
// icons above. Sun by day (phase 0..59%), pale crescent moon by night (phase 60..99%).
enum { kDayIcon = 8 };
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

// Ticket 136: the day counter beside the sun/moon icon: "D" plus the day number
// (g_ow.clock / kOwDayFrames + 1, so day 1 at the start), drawn with the coin count's small
// digits and dark plate, above the icon - the heart row starts 2 px right of the icon and the
// coin plate sits below it, so above is the only spot that overlaps nothing. Up to 4 digits;
// 9999 beyond. Read-only, like the rest of this file.
static void DayCount(const Canvas *c, int x, int y) {
  uint32_t day = g_ow.clock / kOwDayFrames + 1;
  if (day > 9999)
    day = 9999;
  char text[8];
  int len = snprintf(text, sizeof(text), "D%u", (unsigned)day);
  Fill(c, x - 1, y - 1, 2 + 6 * len, 9, 0xff10141c);
  Text(c, x, y, text, 0xffffffff);
}

// kOwMaxHp/2 hearts for hp points, left to right, centred inside the kBarW-wide bar at (x, y).
static void Hearts(const Canvas *c, int x, int y, int hp) {
  if (hp < 0)
    hp = 0;
  if (hp > kOwMaxHp)
    hp = kOwMaxHp;
  int x0 = x + (kBarW - (kOwMaxHp / 2 * (kHeartW + kHeartGap) - kHeartGap)) / 2;
  for (int k = 0; k < kOwMaxHp / 2; k++) {
    int hx = x0 + k * (kHeartW + kHeartGap);
    if (hp >= 2 * k + 2)
      Heart(c, hx, y, kHeartFull);
    else if (hp == 2 * k + 1)
      HeartHalf(c, hx, y);
    else
      Heart(c, hx, y, kHeartEmpty);
  }
}

static void CoinIcon(const Canvas *c, int x, int y) {
  Fill(c, x + 1, y, 4, 8, 0xffdb8400);
  Fill(c, x, y + 1, 6, 6, 0xffffce31);
  Fill(c, x + 1, y + 2, 1, 4, 0xfffff2a0);
  Fill(c, x + 3, y + 2, 1, 4, 0xffbc6300);
}

static void Coins(const Canvas *c, int x, int y, uint32_t balance) {
  char text[11];
  int digits = snprintf(text, sizeof(text), "%u", (unsigned)balance);
  Fill(c, x - 2, y - 2, 13 + 6 * digits, 12, 0xff10141c);
  CoinIcon(c, x, y);
  Text(c, x + 10, y, text, 0xffffffff);
}

static void DialogueBox(const Canvas *c, int player, int y) {
  uint32_t line = g_ow.dialogue.player[player].line;
  Fill(c, 21, y, 214, 30, 0xff10141c);
  Fill(c, 22, y + 1, 212, 28, 0xffffd23f);
  Fill(c, 23, y + 2, 210, 26, 0xff1e222c);
  char label[] = "P1";
  label[1] += player;
  Text(c, 29, y + 6, label, 0xffffd23f);
  Text(c, 29, y + 17, "A/B", 0xffa8d8f0);
  int x = 54;
  for (const char *s = OwTalkText(line); *s; s++) {
    if (*s == '\n') {
      x = 54;
      y += 11;
    } else {
      char glyph[] = {*s, 0};
      Text(c, x, y + 6, glyph, 0xffffffff);
      x += 6;
    }
  }
}

// A slot's icon with its count at the bottom right, drawn at (x, y) inside a kCell square.
static void Stack(const Canvas *c, int x, int y, int item, int count) {
  Icon(c, x + 1, y + 1, item);
  if (!item)
    return;
  int nx = x + 1 + kIcon - 6 * (count > 9 ? 2 : 1) + 1;
  Number(c, nx + 1, y + kCell - 7, count, 0xff000000);
  Number(c, nx, y + kCell - 8, count, 0xffffffff);
}

static void ChestBox(const Canvas *c, int player, int slot, int y, int rows) {
  const OwChestMenu *m = &g_ow.chests.menu[player];
  const OwChest *box = &g_ow.chests.table.entries[m->index - 1];
  const OwInv *v = &g_ow.inv[slot];
  Fill(c, 9, y, 238, 28 + rows * 16, 0xff10141c);
  char title[] = "P1  CHEST";
  title[1] += player;
  Text(c, 14, y + 3, title, 0xffffd23f);
  Text(c, 131, y + 3, "INVENTORY", 0xffffffff);
  for (int side = 0; side < 2; side++) {
    int x = 14 + side * 117;
    int first = side == m->side && m->row >= rows ? m->row - rows + 1 : 0;
    for (int i = first; i < first + rows; i++) {
      int sy = y + 14 + (i - first) * 16;
      int id = side ? v->item[i] : box->item[i];
      int n = side ? v->count[i] : box->count[i];
      Fill(c, x, sy, 111, kCell, side == m->side && i == m->row ? 0xffffd23f : 0xff3a4150);
      Fill(c, x + 1, sy + 1, 109, kCell - 2, 0xff1e222c);
      if (!id) continue;
      if (id == kChestCoins) CoinIcon(c, x + 5, sy + 4);
      else Icon(c, x + 2, sy + 1, id);
      Text(c, x + 17, sy + 4, id == kChestCoins ? "COINS" : OwItem(id)->name, 0xffffffff);
      char amount[8];
      snprintf(amount, sizeof(amount), "%d", n);
      Text(c, x + 94, sy + 4, amount, 0xffffd23f);
    }
  }
  int footer = y + 16 + rows * 16;
  char action[32];
  snprintf(action, sizeof(action), "A %s   %d/%d", m->side ? "STORE" : "TAKE", m->row + 1, m->side ? kOwSlots : kChestSlots);
  Text(c, 14, footer, action, 0xffa8d8f0);
  Text(c, 195, footer, "B CLOSE", 0xffa8d8f0);
}

static void TradeBox(const Canvas *c, int player, int p, int y, int rows) {
  const OwTalk *talk = &g_ow.dialogue.player[player];
  const OwInv *v = &g_ow.inv[p];
  char label[] = "P1";
  label[1] += player;
  Fill(c, 9, y, 238, 28 + rows * 16, 0xff10141c);
  Text(c, 14, y + 3, label, 0xffffd23f);
  if (OwRaidClosed(&g_ow.raids, g_ow.town.left, g_ow.clock)) {
    Text(c, 34, y + 3, "CLOSED   B CLOSE", 0xffffd23f);
    return;
  }
  Coins(c, 170, y + 3, g_ow.coins[p]);
  if (talk->line == kOwUpgrade) {
    OwUpgrade list[kOwSlots];
    int n = OwUpgrades(v, list);
    int cursor = OwListMove(talk->cursor, 0, n);
    int start = cursor >= rows ? cursor - rows + 1 : 0;
    Text(c, 34, y + 3, "UPGRADE", 0xffffffff);
    if (n) {
      char slot[16];
      snprintf(slot, sizeof(slot), "SLOT %d", list[cursor].slot + 1);
      Text(c, 95, y + 3, slot, 0xffa8d8f0);
    } else {
      Text(c, 14, y + 18, "NO TOOLS TO UPGRADE", 0xffa8d8f0);
    }
    for (int i = start; i < n && i < start + rows; i++) {
      OwUpgrade u = list[i];
      int sy = y + 14 + (i - start) * 16;
      Fill(c, 14, sy, 228, kCell, i == cursor ? 0xffffd23f : 0xff3a4150);
      Fill(c, 15, sy + 1, 226, kCell - 2, 0xff1e222c);
      Icon(c, 16, sy + 1, v->item[u.slot]);
      Text(c, 31, sy + 4, OwItem(v->item[u.slot])->name, 0xffffffff);
      char cost[32];
      snprintf(cost, sizeof(cost), "%d %sS %d COINS", kOwUpgradeBars, OwItem(u.bar)->name, u.price);
      Text(c, 106, sy + 4, cost, 0xffffd23f);
    }
    const char *reason = n ? OwUpgradeRefusal(v, g_ow.coins[p], list[cursor]) : NULL;
    int footer = y + 16 + rows * 16;
    if (reason) Text(c, 14, footer, reason, 0xffff8080);
    else if (n) Text(c, 14, footer, "A CONFIRM", 0xffa8d8f0);
    Text(c, 195, footer, "B CLOSE", 0xffa8d8f0);
    return;
  }
  OwOffers o = OwTradeOffers(g_ow.seed, talk->npc, v, g_ow.story.beaten);
  OwMarket market = {&g_ow.dialogue, g_ow.clock / kOwDayFrames, g_ow.town.left, player, g_ow.story.beaten};
  int purse = OwPurseLeft(market, talk->npc);
  Number(c, 167, y + 3, purse, 0xffffd23f);
  Text(c, 34, y + 3, "BUY", 0xffffffff);
  Text(c, 131, y + 3, "SELL", 0xffffffff);
  for (int sell = 0; sell <= 1; sell++) {
    int x = sell ? 131 : 14, n = sell ? o.sells : o.buys;
    int cursor = talk->line == (sell ? kOwSell : kOwBuy) ? talk->cursor : -1;
    int start = cursor >= rows ? cursor - rows + 1 : 0;
    if (!n)
      Text(c, x + 3, y + 18, "EMPTY", cursor >= 0 ? 0xffffd23f : 0xffa8d8f0);
    for (int i = start; i < n && i < start + rows; i++) {
      int sy = y + 14 + (i - start) * 16;
      int item = sell ? v->item[o.slots[i]] : o.stock[i];
      int price = OwPrice(item, sell, OwIsResident(player, g_ow.town.left));
      Fill(c, x, sy, 111, kCell, i == cursor ? 0xffffd23f : 0xff3a4150);
      Fill(c, x + 1, sy + 1, 109, kCell - 2, 0xff1e222c);
      if (sell)
        Stack(c, x + 1, sy, item, v->count[o.slots[i]]);
      else
        Icon(c, x + 2, sy + 1, item);
      Text(c, x + 17, sy + 4, OwItem(item)->name, 0xffffffff);
      Number(c, x + 108 - 6 * (price >= 100 ? 3 : price >= 10 ? 2 : 1), sy + 4, price,
             (sell ? price > purse : g_ow.coins[p] < (uint32_t)price) ? 0xffff8080 : 0xffffd23f);
    }
  }
  Text(c, 14, y + 16 + rows * 16, "A CONFIRM   B CLOSE", 0xffa8d8f0);
  if (o.sells > rows) {
    char pos[12];
    snprintf(pos, sizeof(pos), "%d/%d", talk->line == kOwSell ? talk->cursor + 1 : 1, o.sells);
    Text(c, 201, y + 16 + rows * 16, pos, 0xffa8d8f0);
  }
}

void OwHudDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  DrawBombs(&c);
  if (count > 4)
    count = 4;
  for (int i = 0; i < count && first + i < 4; i++) {
    const OwInv *v = &g_ow.inv[first + i];
    // One bar is centred; two or more form a left/right column pair, filling rows upward.
    int x = count == 1 ? (256 - kBarW) / 2 : i % 2 ? 256 - 8 - kBarW : 8;
    int y = 224 - 4 - kCell - i / 2 * (kCell + 30);
    Fill(&c, x - 2, y - 2, kBarW + 4, kCell + 4, 0xff10141c);
    for (int s = 0; s < kOwHotbar; s++) {
      int sx = x + s * kCell;
      bool sel = s == v->selected;
      Fill(&c, sx, y, kCell, kCell, sel ? 0xffffd23f : 0xff3a4150);
      Fill(&c, sx + 1, y + 1, kCell - 2, kCell - 2, sel ? 0xff4a4220 : 0xff1e222c);
      Icon(&c, sx + 1, y + 1, v->item[s]);
      if (v->item[s]) {
        Number(&c, sx + 1 + (kIcon - 6 * (v->count[s] > 9 ? 2 : 1) + 1) + 1, y + kCell - 8 + 1, v->count[s], 0xff000000);
        Number(&c, sx + 1 + (kIcon - 6 * (v->count[s] > 9 ? 2 : 1) + 1), y + kCell - 8, v->count[s], 0xffffffff);
      }
    }
    // Keep each balance under its own hearts, including shared-screen co-op.
    Coins(&c, x, y - 12, g_ow.coins[first + i]);
    int hy = y - 12 - 2 - kHeartH - 1;
    Hearts(&c, x, hy, g_ow.hp[first + i].hp);
    // Ticket 049: the sun or moon left of the heart row, which is centred in the bar: its
    // first heart sits at x + 3, so the 8 px icon goes at x - 6, one pixel clear of it.
    int ix = x + (kBarW - (kOwMaxHp / 2 * (kHeartW + kHeartGap) - kHeartGap)) / 2 - kDayIcon - 1;
    DayIcon(&c, ix, hy - 1);
    // Ticket 136: the day number above the icon, aligned with its left edge.
    DayCount(&c, ix, hy - 10);
    // Ticket 037: the mining progress bar, above the hearts: 24 x 3, fills as the mine goes on.
    int p = first + i;
    if (g_ow.mine_left[p]) {
      int bx = x + (kBarW - 24) / 2, by = hy - 3 - 2;
      Fill(&c, bx - 1, by - 1, 26, 5, 0xff10141c);
      Fill(&c, bx, by, 24, 3, 0xff3a4150);
      int done = (int)g_ow.mine_total[p] - (int)g_ow.mine_left[p];
      int fill = done * 24 / (g_ow.mine_total[p] ? g_ow.mine_total[p] : 1);
      if (fill > 24)
        fill = 24;
      if (fill > 0)
        Fill(&c, bx, by, fill, 3, 0xffffd23f);
    }
  }
  unsigned phase = g_ow.clock % kOwDayFrames;
  if (phase >= kRaidDusk && phase < kRaidDusk + 180 && g_ow.town.count &&
      OwRaidFind(&g_ow.raids, g_ow.town.left, g_ow.clock / kOwDayFrames + 1)) {
    Fill(&c, 103, 26, 50, 17, 0xffffd23f);
    Fill(&c, 104, 27, 48, 15, 0xff951d23);
    Text(&c, 114, 31, "RAID", 0xffffffff);
    Fill(&c, 139, 31, 2, 5, 0xffffffff);
    Fill(&c, 139, 37, 2, 1, 0xffffffff);
  }
  int top = 6, trades = 0, lines = 0;
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i);
    if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
    int line = g_ow.dialogue.player[player].line;
    if (g_ow.chests.menu[player].index || OwShopOpen(line)) trades++;
    else if (line) lines++;
  }
  // Share the screen vertically when multiple local players are talking.
  int rows = trades ? ((200 - 32 * lines) / trades - 30) / 16 : 0;
  if (rows > kOwStockMax) rows = kOwStockMax;
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i);
    if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
    int line = g_ow.dialogue.player[player].line;
    if (g_ow.chests.menu[player].index) {
      ChestBox(&c, player, i, top, rows);
      top += 30 + rows * 16;
    } else if (OwShopOpen(line)) {
      TradeBox(&c, player, i, top, rows);
      top += 30 + rows * 16;
    } else if (line) {
      DialogueBox(&c, player, top);
      top += 32;
    }
  }
  const char *cam = OwCamText();
  if (cam) {  // SMW_OW_CAMTUNE: the live camera values, with lines showing the up/down thresholds.
    Fill(&c, 0, g_ow_cam.up, 6, 1, 0xff40ff40), Fill(&c, 0, g_ow_cam.down, 6, 1, 0xffff4040);
    Text(&c, 8, 8, cam, 0xffffffff);
  }
}

// Ticket 137: name tags above the heads of the villagers near the local player, "PIP - TRADER"
// on the dark plate, in the overlay pass after the world and before the HUD. Render only: reads
// g_ow.town and the camera, writes pixels; nothing enters the snapshot or the hash.
static const char *const kNpcNames[32] = {
    "PIP",    "MOSS",   "TANSY",  "BRAM",   "OLIVE",  "RUFUS",  "FERN",   "SAGE",
    "DAISY",  "CLOVER", "ROBIN",  "WREN",   "HAZEL",  "MAPLE",  "BIRCH",  "CEDAR",
    "POPPY",  "LUPIN",  "ASTER",  "IRIS",   "BASIL",  "THYME",  "SPROUT", "NETTLE",
    "ROSE",   "LILY",   "VINE",   "OAK",    "ELM",    "ASH",    "WILLOW", "BRIAR",
};
static const char *const kNpcRoleWords[kNpcRoles] = {"TRADER", "SMITH", "GUIDE", "INNKEEPER"};

void OwNpcTagsDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  const OwTown *town = &g_ow.town;
  if (!town->count)
    return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i);
    if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
    // The player's centre and feet in window pixels, as the talk target reads them (ow_mode.c).
    int px = (int16)*(uint16 *)SmwPlayerCtxByte(i, &player_xpos) + 8;
    int py = (int16)*(uint16 *)SmwPlayerCtxByte(i, &player_ypos) + 32;
    for (int k = 0; k < town->count; k++) {
      const OwNpc *a = &town->actors[k];
      if (a->state == kNpcInside) continue;
      // The sprite's left and the floor line in window pixels, as SmwDrawTownLine draws them.
      int nx = (town->left - g_ow.window_x0) * 16 + a->x;
      int ny = (town->floor - g_ow.window_y0) * 16;
      if (abs(nx + 8 - px) > 48 || abs(ny - py) > 32) continue;  // 3 tiles across, 2 down.
      char tag[24];
      snprintf(tag, sizeof(tag), "%s - %s", kNpcNames[a->id % 32], kNpcRoleWords[a->role % kNpcRoles]);
      int tw = 6 * (int)strlen(tag) - 1;
      // The sprite's screen position, then the plate centred over the head, 2 px above it.
      int bx = nx - (int16)mirror_current_layer1_xpos + 8 - (tw + 2) / 2;
      int by = ny - 32 - (int16)mirror_current_layer1_ypos - 11;
      if (bx < 0) bx = 0;
      if (bx + tw + 2 > 256) bx = 256 - tw - 2;
      if (by < 0) by = 0;
      Fill(&c, bx, by, tw + 2, 9, 0xff10141c);
      Text(&c, bx + 1, by + 1, tag, 0xffffffff);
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
static struct { int32_t last_left; int frames; } kVillageBanner[4] = {
  { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 }, { INT32_MIN, 0 },
};

void OwVillageBannerDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int first, int count) {
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  for (int i = first; i < first + count && i < 4; i++) {
    int player = OwZonePlayer(i);
    if (g_ow_zones && player != OwZoneLocalPlayer()) continue;
    // The player's world tile column and row, as OwInvUiDraw reads them.
    int tx = g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(player, &player_xpos) + 8) / 16;
    int ty = g_ow.window_y0 + (*(uint16 *)SmwPlayerCtxByte(player, &player_ypos) + 16) / 16;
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
    } else if (v.count)
      left = v.left;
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
    int tw = 6 * (int)strlen(text) - 1;  // The tags' measure: 6 px per letter.
    int bx = (256 - tw - 2) / 2, by = 8;  // Centred near the top, clear of the raid banner at row 26.
    Fill(&c, bx, by, tw + 2, 9, 0xff10141c);
    Text(&c, bx + 1, by + 1, text, 0xffffffff);
  }
}

// Ticket 039: the same colors at 40 % brightness, and Icon drawn with them, for crafting
// rows that cannot be made yet (the row is dimmed).
static uint32_t DimColor(uint32_t col) {
  return 0xff000000u | (uint32_t)(((col >> 16) & 0xff) * 40 / 100) << 16 |
         (uint32_t)(((col >> 8) & 0xff) * 40 / 100) << 8 | (uint32_t)((col & 0xff) * 40 / 100);
}

static void IconDim(const Canvas *c, int x, int y, int item) {
  switch (item) {
    case kOwItemMushroom:
      Fill(c, x + 1, y, kIcon - 2, 6, DimColor(0xffd82800));
      Fill(c, x + 3, y + 6, 6, kIcon - 6, DimColor(0xffffffff));
      return;
    case kOwItemCape:
      Fill(c, x + 4, y, 4, 3, DimColor(0xffffd800));
      Fill(c, x + 2, y + 3, 8, 4, DimColor(0xffffd800));
      Fill(c, x, y + 7, kIcon, 5, DimColor(0xffffd800));
      return;
    case kOwItemFlower:
      Fill(c, x + 2, y, 8, 6, DimColor(0xffff8c00));
      Fill(c, x + 5, y + 6, 2, kIcon - 6, DimColor(0xff5fb83c));
      return;
    default:
      break;
  }
  const OwItemDef *def = OwItem(item);
  if (def->kind == kKindTool) {
    ToolArt(c, def, x + 1, y + 10, 1, 6, -6, true);
    return;
  }
  if (def->kind == kKindNone || ItemMark(c, x, y, item, true))
    return;
  Fill(c, x, y, kIcon, kIcon, DimColor(def->edge));
  Fill(c, x + 1, y + 1, kIcon - 2, kIcon - 2, DimColor(def->body));
  if (item == kOwGrass)
    Fill(c, x + 1, y + 6, kIcon - 2, kIcon - 7, DimColor(OwItem(kOwDirt)->body));
}

// Inventory screen (tickets 017, 030) of player p, with its two pages (ticket 039): Inventory
// is 4 rows x 8, hotbar on top, cursor, held stack, info strip below, and the equip cell under
// the grid. Crafting lists the recipes (8 visible rows around the recipe cursor): output icon +
// name, inputs as icon + count, dimmed when they cannot be made yet, the cursor row highlighted.
void OwInvUiDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  if (!v->open)
    return;
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  int x0 = (256 - kBarW) / 2, y0 = 40;
  char info[48];  // World tile of the player, from the saved player context (p is a game player).
  int tx = g_ow.window_x0 + (*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8) / 16, ty = (*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 16) / 16;
  snprintf(info, sizeof(info), "SEED %llu  X %d Y %d", (unsigned long long)g_ow.seed, tx, ty);
  if (v->page) {  // Ticket 039: the crafting page.
    uint8_t stations = OwStationsNear(tx, ty, OwTileAt);
    int pw = 236, px = (256 - pw) / 2, py = 26;
    int visible[256], n = 0, cursor = 0;
    for (int i = 0; i < kOwRecipeCount; i++) {
      if (!OwRecipeVisible(kOwRecipes[i].out)) continue;
      if (i == v->rcursor) cursor = n;
      visible[n++] = i;
    }
    int rows = n < 8 ? n : 8;
    int start = cursor - 3;
    if (start < 0)
      start = 0;
    if (start > n - rows)
      start = n - rows;
    Fill(&c, px - 5, py - 17, pw + 10, 61 + rows * (kCell + 2), 0xff10141c);
    // Ticket 051: the title above the panel, its last row 2 px clear of the panel's top edge.
    Text(&c, px, py - 13, "CRAFTING", 0xffffffff);
    for (int row = 0; row < rows; row++) {
      int i = visible[start + row], y = py + row * (kCell + 2);
      const OwRecipe *r = &kOwRecipes[i];
      bool can = OwCanCraft(v, r, stations);
      Fill(&c, px, y, pw, kCell, i == v->rcursor ? 0xffffd23f : 0xff3a4150);
      Fill(&c, px + 1, y + 1, pw - 2, kCell - 2, can ? 0xff1e222c : 0xff14161c);
      if (can)
        Icon(&c, px + 2, y + 1, r->out);
      else
        IconDim(&c, px + 2, y + 1, r->out);
      Text(&c, px + 16, y + 4, OwItem(r->out)->name, can ? 0xffffffff : 0xff6a6e78);
      if (r->out_count > 1) Number(&c, px + 88, y + 4, r->out_count, 0xffffd23f);
      bool near = !r->station || (stations & (1u << r->station));
      Text(&c, px + 95, y + 4, OwStationName(r->station), near ? 0xff9edcca : 0xffffb765);
      for (int j = 0; j < 3 && r->in[j]; j++) {  // Inputs, right to left: icon + count.
        int ix = px + pw - 27 * (j + 1) + 2;
        bool have = OwInvCount(v, r->in[j]) >= r->in_count[j];
        if (have)
          Icon(&c, ix, y + 1, r->in[j]);
        else
          IconDim(&c, ix, y + 1, r->in[j]);
        Number(&c, ix + 13, y + 4, r->in_count[j], have ? 0xffffffff : 0xff6a6e78);
      }
    }
    int footer = py + 4 + rows * (kCell + 2);
    const OwRecipe *selected = &kOwRecipes[v->rcursor];
    for (int j = 0; j < 3 && selected->in[j]; j++) {
      int id = selected->in[j], have = OwInvCount(v, id);
      snprintf(info, sizeof(info), "%s %d/%d", OwItem(id)->name, have, selected->in_count[j]);
      Text(&c, px, footer + j * 10, info, have >= selected->in_count[j] ? 0xff9edcca : 0xff9097a5);
    }
    snprintf(info, sizeof(info), "LEFT RIGHT STATION  Y CRAFT  %d/%d", cursor + 1, n);
    Text(&c, px, footer + 30, info, 0xffffffff);
    return;
  }
  Fill(&c, x0 - 6, y0 - 20, kBarW + 12, 14, 0xff10141c);
  Text(&c, x0, y0 - 16, "INVENTORY", 0xffffffff);  // Ticket 039: the page title at the top.
  int ex = x0, ey = y0 + 4 * kCell + 6;  // Equip cell: one cell below the grid, left-aligned.
  int key_y = ey + kCell + 4;
  int info_y = key_y + kCell + 5;
  Fill(&c, x0 - 6, y0 - 6, kBarW + 12, info_y + 13 - (y0 - 6), 0xff10141c);
  for (int i = 0; i < kOwSlots; i++) {
    int sx = x0 + i % 8 * kCell, sy = y0 + i / 8 * kCell + (i >= 8) * 3;  // A gap under the hotbar row.
    Fill(&c, sx, sy, kCell, kCell, i == v->cursor ? 0xffffd23f : 0xff3a4150);
    Fill(&c, sx + 1, sy + 1, kCell - 2, kCell - 2, i == v->selected ? 0xff4a4220 : 0xff1e222c);
    Stack(&c, sx, sy, v->item[i], v->count[i]);
  }
  const uint8_t gear[] = {v->equip, v->helm, v->vest};
  const char *labels[] = {"PWR", "HLM", "VST"};
  for (int i = 0; i < 3; i++) {
    int x = ex + i * 38;
    Fill(&c, x, ey, kCell, kCell, v->cursor == 32 + i ? 0xffffd23f : 0xff3a4150);
    Fill(&c, x + 1, ey + 1, kCell - 2, kCell - 2, 0xff1e222c);
    Icon(&c, x + 1, ey + 1, gear[i]);
    Text(&c, x + 16, ey + 3, labels[i], 0xffffffff);
  }
  int focus = v->cursor >= 32 ? gear[v->cursor - 32] : v->item[v->cursor];
  if (focus || v->hcount || v->cursor >= 32)
    snprintf(info, sizeof(info), "%s DEF %d", OwItem(v->hcount ? v->hitem : focus)->name, OwArmor(v));
  for (int i = 0; i < kOwKeyCount; i++) {
    int x = x0 + 1 + i * 16;
    bool held = OwStoryHasKey(OwZonePlayer(p), i + 1);
    const OwItemDef *key = OwItem(kOwItemKey1 + i);
    Fill(&c, x, key_y, kCell, kCell, held ? 0xffffffff : 0xff3a4150);
    Fill(&c, x + 1, key_y + 1, 12, 12, held ? key->body : 0xff1e222c);
    Number(&c, x + 5, key_y + 3, i + 1, held ? key->edge : 0xff757d91);
  }
  if (v->hcount) {  // The held stack rides on the cursor, offset so the slot underneath stays visible.
    int sx = v->cursor >= 32 ? ex + (v->cursor - 32) * 38 + 5 : x0 + v->cursor % 8 * kCell + 5;
    int sy = v->cursor >= 32 ? ey + 5 : y0 + v->cursor / 8 * kCell + (v->cursor >= 8) * 3 + 5;
    Fill(&c, sx, sy, kCell, kCell, 0xffffd23f);
    Fill(&c, sx + 1, sy + 1, kCell - 2, kCell - 2, 0xff2c3040);
    Stack(&c, sx, sy, v->hitem, v->hcount);
  }
  Text(&c, x0, info_y, info, 0xffffffff);
}

// Ticket 042: the selector - the outline on the tile a player's next action hits. Read-only, like the rest of
// this file: it recomputes the pure OwAimTarget from the player's saved context (as OwInvUiDraw reads the
// position) and reads the level table directly, so no simulation state and no self-check hash changes.
// White: the solid block Y would break with the selected item. Yellow: while that player is mining.
// Light blue: the air tile X could place on (ticket 041: a solid neighbour, and a block item selected).
// Nothing otherwise, and nothing while the inventory screen is open.

// A `thick` px border of the `size`x`size` box at canvas (x, y), clipped to the 256x224 native
// area. Ticket 051: the selector's outline is drawn with it twice - a 1 px dark outer edge plus
// the 2 px colour border - so it reads on any tile.
static void Border(const Canvas *c, int x, int y, int size, int thick, uint32_t color) {
  int x0 = IntMax(x, 0), x1 = IntMin(x + size, 256), y0 = IntMax(y, 0), y1 = IntMin(y + size, 224);
  if (x0 >= x1 || y0 >= y1)
    return;
  for (int ry = y0; ry < y1; ry++) {
    if (ry - y < thick || y + size - 1 - ry < thick) {  // The box's own top/bottom band: the full visible width.
      Fill(c, x0, ry, x1 - x0, 1, color);
    } else {
      for (int t = 0; t < thick; t++) {  // Left/right border columns, `thick` px in from each edge.
        if (x + t >= x0)
          Fill(c, x + t, ry, 1, 1, color);
        if (x + size - 1 - t < x1)
          Fill(c, x + size - 1 - t, ry, 1, 1, color);
      }
    }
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
  return o >= 0 && (blocks_map16_table_lo[o] != 0x25 || blocks_map16_table_hi[o] != 0);
}

void OwSelectorDraw(uint8_t *pixels, int pitch, int width, int pixel_scale, int p) {
  const OwInv *v = &g_ow.inv[p];
  if (v->open || g_ow.dialogue.player[OwZonePlayer(p)].line || !SmwCoopPlayerAlive(p) || *SmwPlayerCtxByte(p, &player_current_state) == 9)
    return;  // The inventory screen is open, or the player is bubbled or dying.
  DrawThrows(&(Canvas){pixels, pitch, pixel_scale, (width - 256) / 2}, p);
  if (OwToolSwingActive(p)) {
    static const int8_t arc[][2] = {{3, -13}, {7, -11}, {11, -8}, {13, -4}, {13, 1}, {11, 7}};
    const OwSwing *swing = &g_ow.swing[p];
    const OwItemDef *item = OwItem(swing->item);
    int phase = 6 * (item->tool.swing_frames - swing->left) / item->tool.swing_frames;
    OwToolRect box = OwToolHitBox(p);
    int dir = (*SmwPlayerCtxByte(p, &player_facing_direction) & 1) ? 1 : -1;
    int x = box.x + (dir < 0 ? box.w : 0) - (int16)mirror_current_layer1_xpos;
    int y = box.y + box.h / 2 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
    Canvas canvas = {pixels, pitch, pixel_scale, (width - 256) / 2};
    // Fill is unclipped. Keep the entire sweep inside the viewport.
    if (x >= 18 - canvas.offset && x < 256 + canvas.offset - 18 && y >= 17 && y < 212)
      ToolArt(&canvas, item, x, y, dir, arc[phase][0], arc[phase][1], false);
  }
  int tx, ty;
  OwAimTarget(*(uint16 *)SmwPlayerCtxByte(p, &player_xpos), *(uint16 *)SmwPlayerCtxByte(p, &player_ypos),
              (*SmwPlayerCtxByte(p, &player_facing_direction) & 1), (*SmwPlayerCtxByte(p, &io_controller_hold1) & 8) != 0,
              (*SmwPlayerCtxByte(p, &io_controller_hold1) & 4) != 0, *SmwPlayerCtxByte(p, &player_current_power_up) != 0,
              &tx, &ty);
  if (!OwEditAllowed(p, tx, ty)) return;
  int o = SelTile(tx, ty);
  uint32_t color;
  if (OwInvSelectedItem(v) == kOwItemBomb) {
    if (o < 0 || SelSolid(o)) return;
    color = 0xffa8d8f0;
  } else if (SelSolid(o)) {
    if (g_ow.mine_left[p])
      color = 0xffffd23f;  // The mine's own gold, as the progress bar.
    else if (OwMineFrames(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8),
                         OwInvSelectedItem(v)) >= 0)
      color = 0xffffffff;
    else
      return;  // Solid, but Y cannot break it with the selected item.
  } else {
    // Air: light blue only where X could place (ticket 041). A neighbour outside the level table reads
    // as not solid, as in OwPlace.
    if (OwIsNoBuild(g_ow.window_x0 + tx, g_ow.window_y0 + ty) || !OwItemIsBlock(OwInvSelectedItem(v)) ||
        !OwPlaceSupported(tx, ty, OwInvSelectedItem(v)))
      return;
    color = 0xffa8d8f0;
  }
  // The tile's screen position: world pixels minus the layer 1 scroll the frame was drawn with. The NMI copies
  // the mirror variables to BG1HOFS/BG1VOFS after the mode body and before the draw, so they are exactly this
  // frame's camera (and the shake offsets BG1VOFS, exactly as it offsets the frame).
  int sx = tx * 16 - (int16)mirror_current_layer1_xpos;  // Review 042: tx and the scroll are both window-relative.
  int sy = ty * 16 - (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y);
  Canvas c = {pixels, pitch, pixel_scale, (width - 256) / 2};
  // Ticket 051: 2 px wide, with a 1 px dark outer edge so it reads on any tile (it was a hard-to-
  // see 1 px line on grass). Dark gray, as the ticket allows for "0xff000000 at 50%".
  Border(&c, sx, sy, 16, 1, 0xff303030);
  Border(&c, sx + 1, sy + 1, 14, 2, color);
}
