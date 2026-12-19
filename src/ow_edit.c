// Open-world digging (ticket 008). Includes game headers, so the Makefile keeps it out of the unit tests.
#include "ow_edit.h"
#include "ow_aim.h"
#include "ow_mode.h"
#include "ow_world.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

bool OwSetTile(int x, int y, uint16_t map16) {
  if (map16 != 0x25 || x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return false;
  // GenerateTile kind 2 (sub_C077) writes the blank tile into the table and queues the VRAM redraw.
  uint16 sx = blocks_xpos, sy = blocks_ypos;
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
  return true;
}

void OwPlayerEdit(int player) {
  if (g_ow.dig_cooldown[player])
    g_ow.dig_cooldown[player]--;
  if (!OwXHeld() || g_ow.dig_cooldown[player] || player_current_state)
    return;
  int tx, ty;
  OwAimTarget(player_xpos, player_ypos, player_facing_direction & 1, (io_controller_hold1 & 8) != 0,
              (io_controller_hold1 & 4) != 0, player_current_power_up != 0, &tx, &ty);
  if (!OwDigAllowed(tx, ty))
    return;
  int o = (tx >> 4) * 0x1b0 + ty * 16 + (tx & 15);
  if (blocks_map16_table_lo[o] == 0x25 && blocks_map16_table_hi[o] == 0)
    return;  // Already air: no dig, no cooldown.
  if (OwSetTile(tx, ty, 0x25))
    g_ow.dig_cooldown[player] = kOwDigCooldownFrames;
}
