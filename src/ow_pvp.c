// Players against players (ticket 260). The one who is hit is loaded; the others are read from their contexts. The stock
// moment of safety after a hit, a death or an arrival covers this too, so one swing is one hit.
#include "ow_pvp.h"
#include <stdio.h>
#include <stdlib.h>
#include "ow_mode.h"
#include "ow_edit.h"
#include "ow_items.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kPvpBase = 2, kPvpStomp = 4, kPvpFire = 3 };  // A sword's own damage is meant for enemies of 1 to 10 HP: a base on top.

static bool Meets(OwToolRect a, OwToolRect b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static bool FlightHits(OwFlight *f, OwToolRect body) {
  int x = (int32_t)(f->x - (uint32_t)g_ow.window_x0 * 16), y = f->y - g_ow.window_y0 * 16;
  return f->dir && Meets((OwToolRect){x - 5, y - 5, 10, 10}, body);
}

// What the player in slot q does to `body` this frame, 0 for nothing. *from: the side it comes from.
static int Blow(int q, OwToolRect body, int *from) {
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(q, &player_xpos), y = (int16)*(uint16 *)SmwPlayerCtxByte(q, &player_ypos);
  *from = x;
  int item = g_ow.swing[q].item, kind = OwItem(item)->tool.kind;
  if (OwToolSwingActive(q) && (kind == kToolMelee || kind == kToolDig)) {
    OwToolRect box = OwToolHitBox(q);
    if (box.x < x) box.w = x + 8 - box.x;  // From the middle of the one who swings: players can stand in each other.
    else box.w += box.x - x - 8, box.x = x + 8;
    if (Meets(box, body)) return kPvpBase + OwItem(item)->tool.damage;
  }
  OwThrows *t = &g_ow.throws[q];
  if (FlightHits(&t->hammer, body)) {
    t->hammer = (OwFlight){0};
    return kPvpBase + OwItem(kOwItemHammer)->tool.damage;
  }
  if (FlightHits(&t->stone, body)) {
    t->stone = (OwFlight){0};
    return kPvpBase + OwItem(kOwItemSlingshot)->tool.damage;
  }
  if (FlightHits(&t->boomerang, body)) return kPvpBase + OwItem(kOwItemBoomerang)->tool.damage;
  for (int k = 0; k < 10; k++) {
    if (ext_spr_spriteid[k] != 5 || SmwCoopFireballOwner(k) != q) continue;
    int fx = (int16)(ext_spr_xpos_lo[k] | ext_spr_xpos_hi[k] << 8), fy = (int16)(ext_spr_ypos_lo[k] | ext_spr_ypos_hi[k] << 8);
    if (!Meets((OwToolRect){fx, fy, 8, 8}, body)) continue;
    ExtSpr05_MarioFireball_02A045(k);
    return kPvpFire;
  }
  uint8 *speed = SmwPlayerCtxByte(q, &player_yspeed);  // Feet on the head, on the way down.
  if ((int8)*speed > 8 && !*SmwPlayerCtxByte(q, &player_riding_yoshi_flag) &&
      Meets((OwToolRect){x + 3, y + 24, 10, 8}, (OwToolRect){body.x, body.y - 2, body.w, 10})) {
    *speed = (uint8)-64;
    return kPvpStomp;
  }
  return 0;
}

void OwPvpStep(int slot) {
  if (!g_ow.pvp || !g_simultaneous_coop || g_ow.arena || player_current_state || timer_player_hurt || timer_star_power ||
      timer_end_level || misc_game_mode != 20)
    return;
  bool big = player_current_power_up != 0;
  OwToolRect body = {(int16)player_xpos + 2, (int16)player_ypos + (big ? 8 : 16), 12, big ? 24 : 16};
  for (int q = 0; q < OwZoneSlots(); q++) {
    int from, damage;
    if (q == slot || !SmwCoopSlotActive(q) || *SmwPlayerCtxByte(q, &player_current_state) || !(damage = Blow(q, body, &from)))
      continue;
    player_xspeed = (uint8)(from < (int16)player_xpos ? 32 : -32);
    OwPlayerHurt(damage);
    if (getenv("SMW_OW_LOG"))
      printf("ow pvp f%u p%d hits p%d for %d, hp %d\n", g_ow.clock, OwZonePlayer(q), OwZonePlayer(slot), damage, g_ow.hp[slot].hp), fflush(stdout);
    return;
  }
}
