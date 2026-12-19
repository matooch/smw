// Open-world level fill (ticket 005).
// Tile table index of column x, row y in a horizontal level: (x >> 4) * 0x1B0 + y * 16 + (x & 15), added to
//   blocks_map16_table_lo (low bytes) / blocks_map16_table_hi (high bytes). 0x1B0 = 27 rows * 16 columns per screen.
//   The stock (non-Lunar-Magic) game uses this fixed layout; L1_Screen_Lo/Hi are only filled for LM ROMs.
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_world.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

// Tileset 0 numbers. Collision: of the dirt-looking tiles only 0x100 is solid (0x1E6, 0x1F0, 0x1EB and the
// level's 0x03F fill are not: Mario falls through them), so every solid tile is 0x100 for now.
uint16_t OwTileToMap16(uint8_t t) {
  switch (t) {
  case kOwGrass: return 0x100;
  case kOwDirt: return 0x100;
  case kOwStone: return 0x100;
  default: return 0x25;  // The level's blank tile.
  }
}

void OwFillLevelTable(void) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  OwGenWindow(g_ow.seed, win);
  for (int x = 0; x < kOwWindowW; x++) {
    for (int y = 0; y < kOwWindowH; y++) {
      uint16_t m = OwTileToMap16(win[y][x]);
      int o = (x >> 4) * 0x1b0 + y * 16 + (x & 15);
      blocks_map16_table_lo[o] = m & 0xff;
      blocks_map16_table_hi[o] = m >> 8;
    }
  }
  // The window is 32 screens wide; let collision and the camera use all of it.
  misc_screens_in_lvl = 32;
  camera_last_screen_horiz = 32;
}

void OwSpawnPlayer(void) {
  player_xpos = 16 * 16;
  player_ypos = OwSurfaceRow(g_ow.seed, 16) * 16 - 32;  // Small Mario's ypos is 32 above his feet.
}
