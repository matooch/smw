// Open-world BG1 extension. All scratch data is discarded between draws, including rollback replays.
#include "ow_render.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_terrain_render.h"
#include "ow_world.h"
#include "snes/ppu.h"
#include "common_cpu_infra.h"
#include "funcs.h"
#include "variables.h"

// The blend field samples the same few cells many times per pixel. Memoize material reads for this draw only.
static struct { int x, y, id; } cells[32][64];

static int Material(int x, int y) {
  int i = y & 31, j = x & 63;
  if (!cells[i][j].id || cells[i][j].x != x || cells[i][j].y != y) {
    cells[i][j].x = x;
    cells[i][j].y = y;
    cells[i][j].id = 1 + OwTileAt(x, y - g_ow.window_y0);
  }
  return cells[i][j].id - 1;
}

static bool TerrainRun(int screen_x, int scroll, int y, int n, uint16_t *colors, bool *in_front) {
  int camera_x = (int16_t)mirror_current_layer1_xpos;
  int x = camera_x + ((scroll - camera_x + 256) & 511) - 256 + screen_x;
  // Unwrap about the middle of the view so both 112-line margins fit in the same 512-row period.
  int center = (int16_t)mirror_current_layer1_ypos + 112;
  y = center + ((y - center + 256) & 511) - 256;
  int wx = x + 16 * g_ow.window_x0, wy = y + 16 * g_ow.window_y0;
  bool inside = x >= 0 && x < 16 * kOwWindowW && y >= 0 && y < 16 * kOwWindowH;
  if (!OwTerrainRenderRun(Material, wx, wy, n, colors)) {
    if (inside)
      return false;  // Leave native objects to the wide foreground renderer.
    memset(colors, 0, n * sizeof(*colors));  // Air beyond the table must not wrap to a native tile.
  }
  *in_front = false;
  if (inside && !OwPassable(Material(wx >> 4, wy >> 4))) {
    int o = (x >> 8) * 0x1b0 + (y & ~15) + ((x >> 4) & 15);
    uint16_t block = blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8;
    const uint16_t *words = Lm_GetMap16RomAddr(block);
    *in_front = (words[((x & 8) >> 2) | ((y & 8) >> 3)] & 0x2000) != 0;
  }
  return true;
}

bool OwRenderConfigure(Ppu *ppu) {
  ppu->extTerrainRun = NULL;
  if (!g_ow.active || !ppu->drawStatusBar)
    return false;
  const char *setting = getenv("SMW_OW_TERRAIN");
  if ((setting && !strcmp(setting, "0")) || !OwTerrainRenderReady())
    return false;
  memset(cells, 0, sizeof(cells));
  ppu->extTerrainRun = TerrainRun;
  ppu->fullWorldForeground = true;
  return true;
}
