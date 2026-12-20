// Open-world digging (ticket 008) and breaking with a held Y (ticket 037). Includes game headers, so the
// Makefile keeps it out of the unit tests.
//
// Frame order (player 0): PollJoypadInputs (NMI, right after the previous frame's mode body) ->
// OwPlayerInput -> ... -> OwPlayerEdit, which runs after GameMode14_InLevel_HandlePlayerState. So a
// press/held Y that starts a mine is masked from the *next* frame's NMI poll, one frame after the game
// state ran with the unmasked Y (the press frame itself). Extra players mask inside SmwStepExtraPlayer,
// before GameMode14_InLevel_HandlePlayerState, so their run/fire stops the same frame.
#include <stdio.h>
#include <stdlib.h>
#include "ow_edit.h"
#include "ow_aim.h"
#include "ow_inv.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_world.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

bool OwSetTile(int x, int y, uint16_t map16) {
  if (!OwEditRoom())
    return false;
  if ((map16 != 0x25 && OwTileToMap16(OwMap16ToTile(map16)) != map16) || x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return false;
  // GenerateTile kind 2 (sub_C077) writes the blank tile into the table and queues the VRAM redraw; no kind writes
  // a solid, so for that we patch the table and the four Map16 words of the stripe it just queued.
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
  if (map16 != 0x25) {
    int o = (x >> 4) * 0x1b0 + y * 16 + (x & 15);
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

// SMW_OW_LOG=1 (ticket 037): one line per mine start/break/cancel.
static bool OwMineLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// Tile (tx, ty) in window columns, or -1 when the aim is not inside the world.
static int AimTile(int tx, int ty) {
  if (!OwDigAllowed(g_ow.window_x0, tx, ty))
    return -1;
  return (tx >> 4) * 0x1b0 + ty * 16 + (tx & 15);
}

// True when the aim tile is solid (anything but the blank tile 0x25).
static bool AimSolid(int o) {
  return o >= 0 && (blocks_map16_table_lo[o] != 0x25 || blocks_map16_table_hi[o] != 0);
}

// Ticket 037: a fresh Y press (press1 bit 0x40) while aiming at a solid, diggable block starts the mine and
// masks Y, so the next frame's player code sees no Y. Returns true when a mine is running (or just started).
static bool OwMineStart(int player, int tx, int ty) {
  if (player_current_state || g_ow.inv[player].open)
    return false;
  int o = AimTile(tx, ty);
  if (!AimSolid(o))
    return false;  // Air or an unaimable tile: the press goes to the game as before (run, grab, fireball, cape).
  uint8_t tile = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  int frames = OwDigFrames(tile, OwInvSelectedItem(&g_ow.inv[player]));
  if (frames < 0)
    return false;  // Undiggable (hardness 0 or the tier is too low): the press goes to the game.
  g_ow.mine_x[player] = (uint16)(g_ow.window_x0 + tx);
  g_ow.mine_y[player] = (uint8)ty;
  g_ow.mine_left[player] = (uint8_t)frames;
  g_ow.mine_total[player] = (uint8_t)frames;
  io_controller_hold1 &= ~0x40;
  io_controller_press1 &= ~0x40;
  if (OwMineLog())
    printf("ow mine start p%d x %d tile %d,%d item %d frames %d\n", player, player_xpos, tx, ty, tile, frames), fflush(stdout);
  return true;
}

// Ticket 037: Y held and the aim still the same tile: count down. At 0 the tile breaks and the item is added.
// Releasing Y, aiming elsewhere, the tile vanishing or a hurt cancel the mine.
static void OwMineContinue(int player, int tx, int ty) {
  int wx = g_ow.window_x0 + tx, wy = ty;
  if (!(io_controller_hold1 & 0x40) || player_current_state || g_ow.inv[player].open ||
      wx != (int)g_ow.mine_x[player] || wy != (int)g_ow.mine_y[player]) {
    if (OwMineLog() && (io_controller_hold1 & 0x40) == 0)
      printf("ow mine cancel p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    g_ow.mine_left[player] = 0;
    return;
  }
  int o = AimTile(tx, ty);
  if (!AimSolid(o) || OwDigFrames(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8),
                                  OwInvSelectedItem(&g_ow.inv[player])) < 0) {
    if (OwMineLog())
      printf("ow mine cancel p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    g_ow.mine_left[player] = 0;
    return;
  }
  if (--g_ow.mine_left[player]) {  // Keep Y masked while the mine runs.
    io_controller_hold1 &= ~0x40;
    io_controller_press1 &= ~0x40;
    return;
  }
  uint8_t tile = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  if (OwSetTile(tx, ty, 0x25)) {
    g_ow.mine_left[player] = 0;
    if (OwMineLog())
      printf("ow mine break p%d x %d tile %d,%d item %d\n", player, player_xpos, tx, ty, tile), fflush(stdout);
    if (tile)
      OwInvAdd(&g_ow.inv[player], tile);  // Full: the block is lost.
  }
}

// Ticket 037: X only places, with today's latch and cooldown. X toward a solid tile does nothing; a place
// needs air. Ticket 041: and at least one of the four neighbours solid (a neighbour outside the level
// table, as at the window edges, counts as not solid), so no block floats in mid-air.
static void OwPlace(int player, int tx, int ty) {
  int o = AimTile(tx, ty);
  if (o < 0 || g_ow.dig_cooldown[player])
    return;
  OwInv *inv = &g_ow.inv[player];
  if (g_ow.edit_mode[player] != kOwEditPlace)
    return;
  if (AimSolid(o) || !OwItemIsBlock(OwInvSelectedItem(inv)))  // Only blocks place (ticket 029); X toward a solid does nothing.
    return;
  if (!OwHasSolidNeighbour(AimSolid(AimTile(tx - 1, ty)), AimSolid(AimTile(tx + 1, ty)),
                           AimSolid(AimTile(tx, ty - 1)), AimSolid(AimTile(tx, ty + 1)))) {
    if (getenv("SMW_OW_TRACE"))
      printf("ow place refused (no neighbour) p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    return;
  }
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

void OwPlayerEdit(int player) {
  if (g_ow.dig_cooldown[player])
    g_ow.dig_cooldown[player]--;
  if (player_current_state) {  // Hurt or dying: the mine is cancelled (the hurt path also clears it).
    g_ow.mine_left[player] = 0;
    g_ow.edit_mode[player] = kOwEditIdle;
    return;
  }
  int tx, ty;
  OwAimTarget(player_xpos, player_ypos, player_facing_direction & 1, (io_controller_hold1 & 8) != 0,
              (io_controller_hold1 & 4) != 0, player_current_power_up != 0, &tx, &ty);
  // A mine in progress keeps running on Y held, even when Y is no longer in the pad bits.
  if (g_ow.mine_left[player] || (io_controller_press1 & 0x40) != 0) {
    if (OwMineStart(player, tx, ty))
      return;
    OwMineContinue(player, tx, ty);
    if (!g_ow.mine_left[player])
      g_ow.mine_left[player] = 0;
  } else if (g_ow.mine_left[player]) {
    g_ow.mine_left[player] = 0;  // Y was released between frames: cancel.
  }
  if (OwXHeld()) {
    if (g_ow.edit_mode[player] == kOwEditIdle) {
      bool allowed = OwDigAllowed(g_ow.window_x0, tx, ty);
      g_ow.edit_mode[player] = OwEditLatch(allowed, allowed && AimSolid(AimTile(tx, ty)));
    }
    OwPlace(player, tx, ty);
  } else {
    g_ow.edit_mode[player] = kOwEditIdle;
  }
}

// Ticket 037: a hit cancels the mining of the hit player (loaded context, as in OwPlayerHurt).
void OwMineCancel(int player) {
  g_ow.mine_left[player] = 0;
}