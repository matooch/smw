// Open-world digging (ticket 008). Includes game headers, so the Makefile keeps it out of the unit tests.
#include <stdio.h>
#include <stdlib.h>
#include "ow_edit.h"
#include "ow_aim.h"
#include "ow_inv.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_world.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

// Writes map16 into the level table at window (x, y) and queues its VRAM redraw the way a dig or place does:
// GenerateTile kind 2 (sub_C077) writes the blank tile into the table and queues a stripe; for a solid we patch the
// table back and rewrite the four Map16 words of that stripe. Off screen: no stripe is queued, the table write still
// happens and there is nothing to redraw.
static void OwSetTileAt(int x, int y, uint16_t map16) {
  int o = (x >> 4) * 0x1b0 + y * 16 + (x & 15);
  uint16 sx = blocks_xpos, sy = blocks_ypos, queued = stripe_image_upload;
  uint8 sk = blocks_map16_to_generate, sl = misc_current_layer_being_processed;
  blocks_xpos = x * 16;
  blocks_ypos = y * 16;
  blocks_map16_to_generate = 2;
  misc_current_layer_being_processed = 0;
  GenerateTile();
  blocks_xpos = sx;
  blocks_ypos = sy;
  blocks_map16_to_generate = sk;
  misc_current_layer_being_processed = sl;
  blocks_map16_table_lo[o] = map16 & 0xff;
  blocks_map16_table_hi[o] = map16 >> 8;
  if (stripe_image_upload != queued) {
    const uint16 *rp = Lm_GetMap16RomAddr(map16);
    uint8 *s = stripe_image_upload_data + queued;
    *(uint16 *)(s + 4) = rp[0];
    *(uint16 *)(s + 12) = rp[1];
    *(uint16 *)(s + 6) = rp[2];
    *(uint16 *)(s + 14) = rp[3];
  }
}

bool OwSetTile(int x, int y, uint16_t map16) {
  if (!OwEditRoom())
    return false;
  if ((map16 != kMap16Blank && OwTileToMap16(OwMap16ToTile(map16)) != map16) || x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return false;
  OwSetTileAt(x, y, map16);
  // Ticket 046: after the tile changed, re-pick the pieces of the 3x3 around it. Looks only: the edit store keeps the
  // tile ids (OwRetileAround writes the table, which the rollback snapshot covers). The changed neighbours are redrawn
  // the same way the edited tile was.
  OwRetileAround(x, y);
  for (int dy = -1; dy <= 1; dy++)
    for (int dx = -1; dx <= 1; dx++) {
      int xx = x + dx, yy = y + dy;
      if ((dx || dy) && xx >= 0 && xx < kOwWindowW && yy >= 0 && yy < kOwWindowH) {
        int o = (xx >> 4) * 0x1b0 + yy * 16 + (xx & 15);
        uint16_t m = blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8;
        if (OwMap16ToTile(m) == kOwGrass || OwMap16ToTile(m) == kOwDirt)
          OwSetTileAt(xx, yy, m);
      }
    }
  return true;
}

// Every living player's body (bubbled, absent and dying players are skipped), not only the placer's: the others' positions sit in their saved contexts.
static bool BodyInTile(int tx, int ty) {
  for (int p = 0; p < (g_simultaneous_coop ? g_simultaneous_players : 1); p++)
    if (SmwCoopPlayerAlive(p) && *SmwPlayerCtxByte(p, &player_current_state) != 9 &&
        OwBodyOverlapsTile(*(uint16 *)SmwPlayerCtxByte(p, &player_xpos), *(uint16 *)SmwPlayerCtxByte(p, &player_ypos),
                           *SmwPlayerCtxByte(p, &player_current_power_up) != 0, tx, ty))
      return true;
  return false;
}

void OwPlayerEdit(int player) {
  if (g_ow.dig_cooldown[player])
    g_ow.dig_cooldown[player]--;
  if (!OwXHeld()) {
    g_ow.edit_mode[player] = kOwEditIdle;
    return;
  }
  if (player_current_state)
    return;
  int tx, ty;
  OwAimTarget(player_xpos, player_ypos, player_facing_direction & 1, (io_controller_hold1 & 8) != 0,
              (io_controller_hold1 & 4) != 0, player_current_power_up != 0, &tx, &ty);
  bool allowed = OwDigAllowed(g_ow.window_x0, tx, ty);
  int o = (tx >> 4) * 0x1b0 + ty * 16 + (tx & 15);
  bool air = allowed && blocks_map16_table_lo[o] == 0x25 && blocks_map16_table_hi[o] == 0;
  if (g_ow.edit_mode[player] == kOwEditIdle)
    g_ow.edit_mode[player] = OwEditLatch(allowed, allowed && !air);
  if (g_ow.dig_cooldown[player] || !allowed)
    return;
  OwInv *inv = &g_ow.inv[player];
  if (g_ow.edit_mode[player] == kOwEditDig && !air) {
    uint8_t tile = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
    if (OwSetTile(tx, ty, 0x25)) {
      g_ow.dig_cooldown[player] = kOwDigCooldownFrames;
      if (tile)
        OwInvAdd(inv, tile);  // Full: the block is lost.
    }
  } else if (g_ow.edit_mode[player] == kOwEditPlace && air && OwItemIsBlock(OwInvSelectedItem(inv))) {  // Only blocks place (ticket 029).
    if (BodyInTile(tx, ty)) {
      if (getenv("SMW_OW_TRACE"))
        printf("ow place blocked p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
      return;
    }
    if (getenv("SMW_OW_TRACE"))
      printf("ow place p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    if (OwSetTile(tx, ty, OwTileToMap16(OwInvSelectedItem(inv)))) {
      OwInvTakeSelected(inv);
      g_ow.dig_cooldown[player] = kOwDigCooldownFrames;
    }
  }
}
