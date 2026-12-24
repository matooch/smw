#ifndef OW_HOUSE_H
#define OW_HOUSE_H
#include "ow_store.h"

// Is there a house around a bed that someone could live in (ticket 190)? Pure: it reads the world and changes nothing.
//
// The room is every cell that can be reached from the bed, up, down and sideways, without going through a solid block or
// a door. A doorway is two cells high: the cell above a door that stands alone belongs to it, open or not.
// - Two floors joined by a hole or a rope are one room, and so one house for one person, whatever beds it has.
// - A floor that is closed off is a room of its own, and needs its own door, light and bed.
// - There are no sloped blocks. What is only solid from above (a cap, a ledge) closes nothing.
// - A bench, a furnace or a chest in the room is furniture, with a wall behind it like everything else. Village houses
//   were built before there were such walls: what still stands there as it was needs none.
enum { kHouseMinW = 5, kHouseMinH = 3, kHouseMaxW = 24, kHouseMaxH = 12 };
enum { kHouseGood, kHouseBed, kHouseWall, kHouseRoof, kHouseFloor, kHouseSmall, kHouseBig, kHouseBackWall, kHouseDoor, kHouseLight, kHouseAnswers };

typedef struct {
  int left, right, top, bottom;  // The cells inside.
  int bed_x, bed_y;    // The first bed, reading left to right from the top: the same whichever bed was asked about.
  int door_x, floor;   // A door that can be walked through, and the ground row under it. Without one, the bed.
} OwRoom;

// kHouseGood, or the first thing missing for the bed at (x, y). room is filled in either way.
int OwHouseCheck(const OwWorldEdits *edits, uint64_t seed, int x, int y, OwRoom *room);
const char *OwHouseNeeds(int answer);  // In capitals, as in "NEEDS A DOOR".
#endif
