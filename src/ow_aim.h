#ifndef OW_AIM_H
#define OW_AIM_H

// Pure dig-aim rules (ticket 008): no game headers, unit-tested in tests/ow_aim_test.c.
#include <stdint.h>
#include <stdbool.h>

enum { kOwDigCooldownFrames = 12, kOwMineGapFrames = 6 };  // Between two placed blocks; between two blocks mined with one press.

// Target tile (column tx, row ty) from the player's pixel position. ypos is the game's player_ypos
// (feet = ypos + 32); big = power-up != 0 (small Mario's head is 16 lower). Up beats Down; neither = in front.
void OwAimTarget(int xpos, int ypos, int facing_right, int up, int down, int big, int *tx, int *ty);
// True if the tile (window column tx, window starting at world column x0) may be dug: inside the window, not a world
// edge wall (world columns 0-1, 2046-2047), not floor rows 25-26.
bool OwDigAllowed(int x0, int tx, int ty);

// Ticket 041: a place is allowed only where the new block touches an existing solid tile (Minecraft/Terraria).
// True when at least one of the four neighbours (left, right, above, below) is solid.
bool OwHasSolidNeighbour(bool l, bool r, bool u, bool d);

// Ticket 145: an aim is a tile offset from the player's own tile, in reach up to 5 tiles away (a circle, 5.5 tiles).
enum { kOwReach = 5 };
// Ticket 192: a controller's selector keeps its place beside the player: `ahead` tiles the way they face (negative: behind
// them) and `down` rows from their feet, both within kOwStepReach. One ahead is the first tile clear of their body.
enum { kOwStepReach = 2 };
void OwAimStepped(int xpos, int ypos, int facing_right, int ahead, int down, int *tx, int *ty);
void OwAimAnchor(int xpos, int ypos, int *cx, int *cy);
bool OwInReach(int dx, int dy);
// Ticket 211: from the anchor tile (cx, cy) towards (*tx, *ty), at most 2 columns and 2 rows away, move (*tx, *ty) to
// the first blocking tile on the way, or leave it. The anchor tile and the tile above it (the player's body) never
// block. For a straight line the tile between is checked. For a diagonal a way counts as open if one of the two side
// tiles of each step is open; if both are blocked the target is the one in the direction the offset is larger, and on a
// tie the horizontal one.
void OwAimFirst(int cx, int cy, int *tx, int *ty, bool (*blocks)(int tx, int ty));
// True if a line from pixel (px, py) gets to tile (tx, ty) before a tile that blocks: a block fully behind others is
// out of sight. The target itself never blocks.
bool OwAimVisible(int px, int py, int tx, int ty, bool (*blocks)(int tx, int ty));
// Ticket 211: a pointer on a block that is in reach but hidden behind others. True if the pointer's tile (tx, ty) is
// in reach and a solid block; (*fx, *fy) becomes the first solid block on the straight line from pixel (px, py) to the
// pointer's tile, or they stay -1 when there is none.
bool OwAimHidden(int px, int py, int tx, int ty, bool (*blocks)(int tx, int ty), int *fx, int *fy);
// True if a player body (SMW clip box: x+2..x+13; y+20 small or y+6 big, down to feet = ypos + 32) overlaps tile (tx, ty).
bool OwBodyOverlapsTile(int xpos, int ypos, int big, int tx, int ty);

#endif
