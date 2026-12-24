#include "ow_house.h"
#include <string.h>

// Room to see that a house is too big, and not just open.
enum { kFillX = 32, kFillY = 20, kFillW = 2 * kFillX + 1, kFillH = 2 * kFillY + 1 };

typedef struct { const OwWorldEdits *edits; uint64_t seed; int x0, y0; } Site;

static int At(const Site *s, int c, int r) { return OwWorldTile(s->edits, s->seed, s->x0 + c, s->y0 + r); }

static bool Solid(int t) { return !OwPassable(t); }

// Solid, a door, or the open top of a doorway.
static bool Closes(const Site *s, int c, int r) {
  int t = At(s, c, r);
  return Solid(t) || t == kOwDoor || (At(s, c, r + 1) == kOwDoor && At(s, c, r + 2) != kOwDoor);
}

// Where it is open, going by what stands around the bed.
static int Open(const Site *s) {
  int left = kFillX, right = kFillX;
  while (left >= kFillX - kHouseMaxW && !Closes(s, left, kFillY)) left--;
  while (right <= kFillX + kHouseMaxW && !Closes(s, right, kFillY)) right++;
  if (left < kFillX - kHouseMaxW || right > kFillX + kHouseMaxW) return kHouseWall;
  for (int way = -1; way <= 1; way += 2)
    for (int c = left + 1; c < right; c++) {
      int r = kFillY;
      while (r >= kFillY - kHouseMaxH && r <= kFillY + kHouseMaxH && !Closes(s, c, r)) r += way;
      if (r < kFillY - kHouseMaxH || r > kFillY + kHouseMaxH) return way < 0 ? kHouseRoof : kHouseFloor;
    }
  return kHouseWall;
}

int OwHouseCheck(const OwWorldEdits *edits, uint64_t seed, int x, int y, OwRoom *room) {
  static const int dx[] = {-1, 1, 0, 0}, dy[] = {0, 0, -1, 1};
  Site s = {edits, seed, x - kFillX, y - kFillY};
  uint8_t seen[kFillH][kFillW] = {{0}};
  int16_t queue[kFillH * kFillW];
  int head = 0, tail = 0;
  bool backed = true, door = false, walk = false, light = false;
  *room = (OwRoom){x, x, y, y, x, y, x, y + 1};
  if (At(&s, kFillX, kFillY) != kOwBed) return kHouseBed;
  seen[kFillY][kFillX] = 1;
  queue[tail++] = kFillY * kFillW + kFillX;
  while (head < tail) {
    int c = queue[head] % kFillW, r = queue[head++] / kFillW, t = At(&s, c, r), wx = s.x0 + c, wy = s.y0 + r;
    if (wx < room->left) room->left = wx;
    if (wx > room->right) room->right = wx;
    if (wy < room->top) room->top = wy;
    if (wy > room->bottom) room->bottom = wy;
    if (t == kOwBed && (wy < room->bed_y || (wy == room->bed_y && wx < room->bed_x))) room->bed_x = wx, room->bed_y = wy;
    light |= t == kOwTorch || t == kMatLamp;
    backed &= OwWallAt(edits, wx, wy) || t == kOwBackWall || ((OwCraftedBlock(t) || t == kOwVillageBench) && t == OwGenTile(seed, wx, wy));
    for (int i = 0; i < 4; i++) {
      int cc = c + dx[i], rr = r + dy[i];
      if (At(&s, cc, rr) == kOwDoor) {
        door = true;
        int feet = At(&s, cc, rr + 1);
        if (!walk && (Solid(feet) || OwOneWay(feet))) walk = true, room->door_x = s.x0 + cc, room->floor = s.y0 + rr + 1;
      }
      if (seen[rr][cc] || Closes(&s, cc, rr)) continue;
      if (!cc || !rr || cc == kFillW - 1 || rr == kFillH - 1) return Open(&s);
      seen[rr][cc] = 1;
      queue[tail++] = rr * kFillW + cc;
    }
  }
  int w = room->right - room->left + 1, h = room->bottom - room->top + 1;
  if (!walk) room->door_x = room->bed_x, room->floor = room->bed_y + 1;
  return w < kHouseMinW || h < kHouseMinH ? kHouseSmall : w > kHouseMaxW || h > kHouseMaxH ? kHouseBig :
         !backed ? kHouseBackWall : !door ? kHouseDoor : !light ? kHouseLight : kHouseGood;
}

const char *OwHouseNeeds(int answer) {
  static const char *const needs[kHouseAnswers] = {"NOTHING", "A BED", "CLOSED WALLS", "A CLOSED ROOF", "A CLOSED FLOOR", "MORE ROOM",
                                                   "LESS ROOM", "MORE BACK WALL", "A DOOR", "A LIGHT"};
  return needs[answer];
}
