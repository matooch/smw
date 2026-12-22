// Open-world enemy spawning (ticket 050): enemies appear in the world, decided by OwSpawnPick
// (ticket 040) inside the simulated frame, so every machine spawns the same enemies at the same
// frames. Called from OwBootStep (src/ow_mode.c) while in-level, after the window rebase; the
// step itself runs once every 8 simulated frames.
//
// Deterministic (WORKFLOW rule 7): the candidate column comes from the frame number and OwHash3 -
// no libc random, no floats, no clock reads. Everything the decision reads (the frame counter,
// the camera, the sprite slots, g_ow.clock) is in the rollback snapshot or identical on every
// machine, and g_ow.spawns counts the spawns in the snapshot and the gameplay hash.
#include <stdio.h>
#include <stdlib.h>
#include "ow_mode.h"
#include "ow_spawn.h"
#include "ow_clock.h"
#include "ow_rng.h"
#include "ow_level.h"
#include "ow_edit.h"
#include "ow_world.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/snes.h"

// SMW_OW_SPAWN=0 turns spawning off; it is on by default in open-world mode.
static int SpawnEnabled(void) {
  static int enabled = -1;
  if (enabled < 0) {
    const char *s = getenv("SMW_OW_SPAWN");
    enabled = s ? atoi(s) : 1;
  }
  return enabled;
}

// SMW_OW_LOG=1: log every spawn (the same switch as the open-world hurt and respawn logs).
static int SpawnLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// The 12 normal sprite slots, the range ProcessNormalSprites walks (ow_shift.c shifts the same 12).
enum { kNormalSlots = 12 };

// The open-world enemies alive now: normal slots with a status whose sprite id is in
// OwEnemyBySprite (ticket 050). Items, smoke and the other non-enemy sprites do not count.
static int OwAliveEnemies(void) {
  int n = 0;
  for (int k = 0; k < kNormalSlots; k++)
    if (spr_current_status[k] && OwEnemyBySprite(spr_spriteid[k]))
      n++;
  return n;
}

// The first air tile above the column's top solid tile: the first solid row from the top, and the
// air tile above it. -1 when the column has no air above its surface (all solid, or all air).
// Rows run 0..kOwWindowH-1, top to bottom.
static int OwSurfaceAirRow(int wx) {
  for (int y = 0; y < kOwWindowH; y++)
    if (!OwPassable(OwTileAt(wx, y)))
      return y > 0 ? y - 1 : -1;
  return -1;
}

// One spawn decision per 8 simulated frames (ticket 050). Called from OwBootStep while
// misc_game_mode == 20, after the window rebase. The frame counter is in the rollback snapshot
// and advances the same on every machine, so the same frames decide the same spawns everywhere.
void OwSpawnGameStep(void) {
  if (!SpawnEnabled())
    return;
  uint32_t frame = g_ow.clock;  // Review 050: in the snapshot; snes_frame_counter is native and not rolled back.
  if (frame % 8)
    return;
  // Scripts 19 and 20 use the normal spawn path with one fixed sparring partner.
  int script = getenv("SMW_OW_SCRIPT") ? atoi(getenv("SMW_OW_SCRIPT")) : 0;
  bool sparring = script == 19 || script == 20;
  if (script == 20 && frame == 400) {
    // Cover the target so autotiling keeps it dirt instead of grass.
    int tx = (player_xpos >> 4) + 3, ty = (player_ypos >> 4) - 2;
    OwSetTile(tx, ty - 1, OwTileToMap16(kOwGrass));
    OwSetTile(tx, ty, OwTileToMap16(kOwDirt));
  }
  if (sparring && frame != 288)
    return;
  // The candidate column: 2 to 4 tiles past the left or right edge of the camera, alternating
  // sides by frame; the distance comes from the frame number and OwHash3, no libc random.
  int side = (int)((frame >> 3) & 1);  // 0: past the left edge, 1: past the right edge.
  uint32_t h = OwHash3(g_ow.seed, (int32_t)frame, (int32_t)side);
  int dist = 6 + (int)(h % 3);  // Review 050: past the widescreen margin (about 4.5 columns each side).
  int camcol = mirror_current_layer1_xpos >> 4;  // The camera's left edge, in level columns.
  int wx = g_ow.window_x0 + camcol + (side ? 16 + dist : -dist);
  if (sparring) wx = g_ow.window_x0 + (player_xpos >> 4) + (script == 20 ? 5 : 4);
  if (wx < g_ow.window_x0 || wx >= g_ow.window_x0 + kOwWindowW)
    return;  // Outside the window: no spawn this step.
  int airrow = OwSurfaceAirRow(wx);
  if (airrow < 0)
    return;  // No air above the column's surface.
  // The spawn position, window-relative pixels like the sprite positions: the candidate tile's
  // centre, so the sprite stands fully inside the column's air and falls onto its surface.
  int x = (wx - (int)g_ow.window_x0) * 16 + 8;
  int y = airrow * 16 + 8;
  uint8_t id = OwSpawnPick(g_ow.seed, frame, wx, airrow, kOwBiomePlains, false, OwAliveEnemies(),
                           OwIsNight(g_ow.clock));
  if (sparring) id = kOwSprKoopaGreen;
  if (!id)
    return;  // At the cap, or the roll came up empty.
  // The stock spawn pattern (SpawnSprite in ow_shift.c, LoadOneSprite in smw_02.c): a free slot,
  // the position, status 1 (init), the id, then the RAM tables. Status 1 runs SprStatus01_Init
  // next frame, which sets status 8 and calls the sprite's init - for these enemies that is the
  // generic init that makes the sprite face the nearest player.
  uint8_t k = FindFreeNormalSpriteSlot_LowPriority();
  if (k == 0xff)
    return;  // No free slot.
  SetSprXYPos(k, (uint16_t)x, (uint16_t)y);
  spr_current_status[k] = 1;
  spr_spriteid[k] = id;
  InitializeNormalSpriteRAMTables(k);
  spr_load_status_table_index[k] = 0xff;  // Not loaded from a level's sprite list.
  g_ow.spawns++;
  if (SpawnLog())
    printf("ow spawn f%u id %02x x %d y %d\n", (unsigned)frame, (unsigned)id, x, y), fflush(stdout);
}