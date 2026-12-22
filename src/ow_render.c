// Open-world BG1 extension. Clear per-draw lookup tables and revalidate composed cells even on rollback replays.
#include "ow_render.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_pocket_draw.h"
#include "ow_scene_draw.h"
#include "ow_terrain_render.h"
#include "ow_fort_draw.h"
#include "ow_gen2.h"
#include "ow_world.h"
#include "snes/ppu.h"
#include "common_cpu_infra.h"
#include "funcs.h"
#include "variables.h"

// The blend field samples the same few cells many times per pixel. Memoize material reads for this draw only.
static struct { int x, y, id, biome; bool wood; OwFortLook fort; } cells[32][64];

static int DrawTile(int x, int y) {
  int i = y & 31, j = x & 63;
  if (!cells[i][j].id || cells[i][j].x != x || cells[i][j].y != y) {
    cells[i][j].x = x;
    cells[i][j].y = y;
    int tile = OwTileAt(x, y - g_ow.window_y0);
    // Render only (ticket 144): the rock, ledges and stalks of an underground biome have its look.
    int depth;
    cells[i][j].biome = OwDeepBiomeAt(g_ow.seed, x, y, &depth);
    // The stump over a stronghold and its shaft are a hollow root: bark, and wood behind.
    cells[i][j].wood = (tile == kMatPlank || tile == kMatBackWall || tile == kMatLedge) && OwFortShaft(g_ow.seed, x, y);
    if (cells[i][j].wood) {
      cells[i][j].biome = kBiomeIdRootHollow;
      tile = tile == kMatPlank ? kMatDirt : tile == kMatBackWall ? kMatAir : tile;
    }
    cells[i][j].id = 1 + (cells[i][j].biome == kBiomeIdCount ? OwSceneLook(g_ow.seed, x, tile) : OwPocketLook(cells[i][j].biome, tile));
    if (OwFortLookAt(x, y, &cells[i][j].fort))  // Bricks behind a stronghold's rooms (ticket 082).
      cells[i][j].biome = kBiomeIdCastleRuins;
    if (cells[i][j].fort.art && tile != kOwTorch)
      cells[i][j].id = 1 + kOwAir;  // Castle stone looks like the walls; a part stands out against them.
  }
  return cells[i][j].id - 1;
}

static int Material(int x, int y) {
  int tile = DrawTile(x, y);
  return tile == kOwTorch ? kOwAir : tile;  // Transparent to terrain blending.
}

// Air runs have no pack pixels. Cache their surface boundary per column for this draw.
static struct { int x, row; } surface[64];
static bool cache_enabled;

// True when a hole in the cell shows a cave wall, not the sky: more than 2 rows below the surface of that column
// (ticket 118). The wall is OwPocketBackdrop; rows outside the window are included, as in 104.
static bool Cave(int tx, int ty) {
  int i = tx & 63;
  if (!cache_enabled || !surface[i].row || surface[i].x != tx) {
    surface[i].x = tx;
    surface[i].row = OwSurface2(g_ow.seed, tx);
  }
  return ty - surface[i].row > 2;
}

// Original torch pixel art (ticket 142). Three flame silhouettes over a
// wrapped wooden handle. Bit 15 marks opaque pixels for the extended PPU.
static uint16_t TorchPixel(int x, int y, int frame) {
  static const char *const flame[3][8] = {
    {"....r..", "...ry..", "..ryr..", ".rryr.r", "ryywyyr", "rywwwyr", ".rywyr.", "..ryr.."},
    {".......", "..r....", "..yr.r.", "r.ryyr.", "rrywyyr", "rywwwyr", ".rywyr.", "..ryr.."},
    {"..r....", "..yr...", "..ryr..", ".ryyrr.", ".rywyyr", "rywwwyr", ".rywyr.", "..ryr.."}
  };
  static const char *const stick[] = {
    ".ddddd.", ".dggbd.", ".ddddd.", "..dbd..", "..dgd..", "..dbd..", "..dbd..", "..ddd.."
  };
  x -= 5;
  if ((unsigned)x >= 7) return 0;
  switch (y < 8 ? flame[frame][y][x] : stick[y - 8][x]) {
  case 'r': return 0x801f | 8 << 5;
  case 'y': return 0x801f | 24 << 5 | 3 << 10;
  case 'w': return 0x801f | 31 << 5 | 22 << 10;
  case 'g': return 0x801c | 18 << 5 | 7 << 10;
  case 'b': return 0x8011 | 8 << 5 | 4 << 10;
  case 'd': return 0x8006 | 3 << 5 | 4 << 10;
  default: return 0;
  }
}

static bool TerrainRun(int screen_x, int scroll, int y, int n, uint16_t *colors, bool *in_front) {
  int camera_x = (int16_t)mirror_current_layer1_xpos;
  int x = camera_x + ((scroll - camera_x + 256) & 511) - 256 + screen_x;
  // Unwrap about the middle of the view so both 112-line margins fit in the same 512-row period.
  int center = (int16_t)mirror_current_layer1_ypos + 112;
  y = center + ((y - center + 256) & 511) - 256;
  int wx = x + 16 * g_ow.window_x0, wy = y + 16 * g_ow.window_y0;
  bool inside = x >= 0 && x < 16 * kOwWindowW && y >= 0 && y < 16 * kOwWindowH;
  int id = Material(wx >> 4, wy >> 4);
  bool torch = DrawTile(wx >> 4, wy >> 4) == kOwTorch;
  OwFortLook part = cells[(wy >> 4) & 31][(wx >> 4) & 63].fort;
  if (part.art && !torch) {
    for (int i = 0; i < n; i++)
      if (!(colors[i] = OwFortPixel(part, (wx + i) & 15, wy & 15, g_ow.clock)))
        colors[i] = OwPocketBackdrop(kBiomeIdCastleRuins, wx + i, wy);
    *in_front = false;
    return true;
  }
  int frame = (g_ow.clock / 7 + (unsigned)(wx >> 4)) % 3;
  for (int i = 0; torch && i < n; i++)
    colors[i] = TorchPixel((wx + i) & 15, wy & 15, frame);
  bool drawn = torch || OwSceneDrawRun(Material, wx, wy, n, colors) || OwPocketDrawRun(Material, wx, wy, n, g_ow.clock, colors) || OwTerrainRenderRun(Material, wx, wy, n, colors);
  bool cave = (drawn || !id) && (cells[(wy >> 4) & 31][(wx >> 4) & 63].wood || Cave(wx >> 4, wy >> 4));
  if (!drawn && !cave && inside)
    return false;  // Leave native objects to the wide foreground renderer.
  if (!drawn)
    memset(colors, 0, n * sizeof(*colors));  // Air beyond the table must not wrap to a native tile.
  if (cave) {
    OwBiomeId biome = cells[(wy >> 4) & 31][(wx >> 4) & 63].biome;
    for (int i = 0; i < n; ++i)
      if (!colors[i])
        colors[i] = OwPocketBackdrop(biome, wx + i, wy);
  }
  *in_front = false;
  if (inside && !OwPassable(id) && id < kMatWater) {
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
  cache_enabled = OwTerrainBeginDraw(Material);
  memset(surface, 0, sizeof(surface));
  memset(cells, 0, sizeof(cells));
  ppu->extTerrainRun = TerrainRun;
  ppu->fullWorldForeground = true;
  return true;
}
