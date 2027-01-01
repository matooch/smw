// Ticket 124: powerups act on the world -- fireballs melt snow and ice.
//
// The fireball code (ExtSpr05_MarioFireball, src/smw_02.c) calls OwFireballWorld
// every frame. A fireball's 16-bit positions are layer-1 window pixels, the same
// space as the spawn positions OwSpawnGameStep writes, so the window column is
// (int16)xpos >> 4 and the window row is (int16)ypos >> 4; OwTileAt reads the
// table inside the window and the generated world outside it. The collision
// point is (xpos + 4, ypos + 8), the point HandleExtendedSpriteLevelCollision
// uses for its own wall check.
//
// Candidates: the tile at the collision point, the tile one column ahead in the
// direction of travel, and the tile one row below (the fireball falls at 3 px a
// frame). When one is SNOW (item 8) or ICE (item 9) it becomes air through
// OwSetTile -- the same write a mine break uses, so the edit is saved and rolled
// back like every other world edit -- and the fireball is removed the way a wall
// hit removes it: ExtSpr05_MarioFireball_02A02C (draw once more) then
// ExtSpr05_MarioFireball_02A045 (the 15-frame smoke puff).
//
// The cape has no target in the current world (see the ticket report): OwDecorate's
// plant and bush decorations are a local overlay that is never stored as world
// tiles and never drawn (ticket 078 is still "later"), and the world is materials
// only -- there are no plant tile ids, so no tile is a cape target.
//
// Simulation rules (WORKFLOW rule 7): integers only, no rand, clock or floats.
// SMW_OW_LOG=1 logs one line per melted tile.
#include <stdio.h>
#include <stdlib.h>
#include "ow_power.h"
#include "ow_edit.h"
#include "ow_enemy.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_world.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/snes.h"

// Snow and ice: OwMat numbers 8 and 9 (ow_gen2.h), which are also their item
// ids in the registry (ticket 034: generated tiles are their item ids).
enum { kOwItemSnow = 8, kOwItemIce = 9 };

// SMW_OW_LOG=1 (ticket 037 pattern): one line per melted tile.
static bool OwMeltLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// Melts window tile (col, row) when it is snow or ice; returns the item id
// melted, 0 otherwise. Outside the window there is nothing OwSetTile can write,
// so the tile (and the fireball) are left alone; that never happens in practice
// (the fireball stays within a screen of the player, the player within the
// rebase distance of the window centre).
static int OwMeltTile(int col, int row) {
  if (col < 0 || col >= kOwWindowW || row < 0 || row >= kOwWindowH)
    return 0;
  uint8_t t = OwTileAt(g_ow.window_x0 + col, row);
  if (t != kOwItemSnow && t != kOwItemIce)
    return 0;
  if (OwMeltLog())
    printf("ow melt: frame %u fireball tile %d,%d item %d -> air\n", (unsigned)snes_frame_counter, g_ow.window_x0 + col, row + (int)g_ow.window_y0, t), fflush(stdout);
  OwSetTile(col, row, kMap16Blank);
  return t;
}

bool OwFireballWorld(uint8_t k) {
  if (!g_ow.active)
    return false;
  // The collision point in window pixels: (xpos + 4, ypos + 8), like the wall
  // collision. The positions are window-relative, so >> 4 gives the window
  // column and row (arithmetic shift: rows above the window stay negative and
  // OwTileAt reads the world for them).
  int cx = (int16)PAIR16(ext_spr_xpos_hi[k], ext_spr_xpos_lo[k]) + 4;
  int cy = (int16)PAIR16(ext_spr_ypos_hi[k], ext_spr_ypos_lo[k]) + 8;
  int col = cx >> 4, row = cy >> 4;
  int dir = (int8)ext_spr_xspeed[k] < 0 ? -1 : 1;
  int slot = SmwCoopFireballOwner(k);
  if (OwBossToolHit(slot, OwIceBall(k) ? kOwItemIceFlower : kOwItemFlower, cx - 4, cy - 4, 8, 8)) {
    ExtSpr05_MarioFireball_02A02C(k);
    ExtSpr05_MarioFireball_02A045(k);
    return true;
  }
  if (OwIceBall(k))
    return false;
  int t = OwMeltTile(col, row);
  t |= OwMeltTile(col + dir, row);
  t |= OwMeltTile(col, row + 1);
  if (!t)
    return false;
  // Remove the fireball the way a wall hit does: draw it once more, then the
  // smoke puff (the caller returns at once).
  ExtSpr05_MarioFireball_02A02C(k);
  ExtSpr05_MarioFireball_02A045(k);
  return true;
}