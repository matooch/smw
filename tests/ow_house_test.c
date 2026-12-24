#include "ow_house.h"
#include "ow_village.h"
#include "ow_items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
enum { X = 5000, Y = 40 };

static OwWorldEdits edits;

static int Tile(char c) {
  switch (c) {
    case '#': return kOwPlank;
    case '^': return kOwRoof;
    case '-': return kOwBackWall;
    case 'D': return kOwDoor;
    case 'B': case 'b': return kOwBed;
    case 'i': return kOwTorch;
    case 'L': return kMatLamp;
    case 'C': return kOwChest;
    case 'W': return kMatBench;
    case 'R': return kMatRope;
    case 'c': return kOwCap;
    case 'v': return kOwVillageBench;
    case 'g': return kOwGrass;
    default: return kOwAir;
  }
}

// Draws the house in the open sky and asks about its first bed. Rows end with '/'. '-' is an old wall, a tile. Behind the
// rest there is one of the new ones, but for ' ', a bed 'b' and blocks.
static int Ask(const char *art, OwRoom *room) {
  OwRoom unused;
  int x = 0, y = 0, bx = 0, by = 0;
  for (int j = -30; j < 60; j++)
    for (int i = -40; i < 80; i++) OwStoreSet(&edits, X + i, Y + j, kOwAir), OwWallSet(&edits, X + i, Y + j, 0);
  for (const char *p = art; *p; p++) {
    if (*p == '/') {
      x = 0, y++;
      continue;
    }
    if (!strchr(" b-#^", *p)) OwWallSet(&edits, X + x, Y + y, kOwItemStoneWall + (x + y) % 5);
    if ((*p == 'B' || *p == 'b') && !bx) bx = X + x, by = Y + y;
    OwStoreSet(&edits, X + x++, Y + y, Tile(*p));
  }
  return OwHouseCheck(&edits, 1234, bx ? bx : X + 1, bx ? by : Y + 1, room ? room : &unused);
}

int main(void) {
  OwRoom room;
  // BALANCE 7.1: 7 wide, 5 high, 4 wall planks and one door. The doorway's top stays open.
  CHECK(Ask("^^^^^^^/#--i--#/ -----#/DB---C#/#######", &room) == kHouseGood);
  CHECK(room.left == X + 1 && room.right == X + 5 && room.top == Y + 1 && room.bottom == Y + 3);
  CHECK(room.bed_x == X + 1 && room.bed_y == Y + 3 && room.door_x == X && room.floor == Y + 4);
  // A village house, whole, with the lamp nobody there has.
  CHECK(Ask("^^^^^^^/#-----#/D--L--D/DB---vD/#######", NULL) == kHouseGood);
  CHECK(Ask("^^^^^^^/#-----#/D-----D/DB---vD/#######", NULL) == kHouseLight);
  // The same in stone with the new walls, one of each kind.
  CHECK(Ask("#######/#..i..#/D.....#/DB...C#/#######", NULL) == kHouseGood);
  // One thing wrong at a time.
  CHECK(Ask("^^^ ^^^/#--i--#/D-----#/DB---C#/#######", NULL) == kHouseRoof);
  CHECK(Ask("^^^c^^^/#--i--#/D-----#/DB---C#/#######", NULL) == kHouseRoof);
  CHECK(Ask("^^^^^^^/#--i--#/D-----#/DB---C#/#### ##", NULL) == kHouseFloor);
  CHECK(Ask("^^^^^^^/#--i--#/D-----#/DB---C /#######", NULL) == kHouseWall);
  CHECK(Ask("^^^^^^^/#--i-- /D-----#/DB---C#/#######", NULL) == kHouseWall);
  CHECK(Ask("^^^^^^^/ --i--#/ -----#/DB---C#/#######", NULL) == kHouseWall);  // Three high is not a doorway.
  CHECK(Ask("^^^^^^^/#--i--#/D-- --#/DB---C#/#######", NULL) == kHouseBackWall);
  CHECK(Ask("^^^^^^^/#--i--#/D.....#/Db...C#/#######", NULL) == kHouseBackWall);
  CHECK(Ask("^^^^^^^/#--i--#/#-----#/#B---C#/#######", NULL) == kHouseDoor);
  CHECK(Ask("^^^^^^^/#--i--#/D-----#/D----C#/#######", NULL) == kHouseBed);
  CHECK(Ask("^^^^^^/#-i--#/D----#/DB--C#/######", NULL) == kHouseSmall);
  CHECK(Ask("^^^^^^^/D--i--#/DB---C#/#######", NULL) == kHouseSmall);
  // A bench is solid and still only furniture. Earth will do for walls.
  CHECK(Ask("ggggggg/g--i--g/D-----g/DBWW-Cg/ggggggg", NULL) == kHouseGood);
  // Two floors and a rope: one house, whichever bed was asked about. Closed off, the upper one has no door.
  CHECK(Ask("^^^^^^^/#-----#/#--i-B#/###R###/#--R--#/D-----#/DB---C#/#######", &room) == kHouseGood);
  CHECK(room.bed_x == X + 5 && room.bed_y == Y + 2 && room.door_x == X && room.floor == Y + 7);
  CHECK(OwHouseCheck(&edits, 1234, X + 1, Y + 6, &room) == kHouseGood && room.bed_x == X + 5 && room.bed_y == Y + 2);
  CHECK(Ask("^^^^^^^/#-----#/#--i-B#/#-----#/#######/#-----#/D-----#/DB---C#/#######", NULL) == kHouseDoor);
  // A door in the roof is a door, but nobody walks out of it.
  CHECK(Ask("^^^D^^^/#--i--#/#-----#/#B---C#/#######", &room) == kHouseGood && room.door_x == room.bed_x && room.floor == Y + 4);
  // The largest, and one more each way.
  for (int w = 24; w <= 25; w++)
    for (int h = 12; h <= 13; h++) {
      char art[600], *p = art;
      for (int j = 0; j < h + 2; j++) {
        for (int i = 0; i < w + 2; i++)
          *p++ = !j || j == h + 1 ? '#' : i == w + 1 ? '#' : !i ? j == h ? 'D' : '#' : j == h && i == w ? 'B' : j == h && i == 1 ? 'L' : '-';
        *p++ = '/';
      }
      *p = 0;
      CHECK(Ask(art, NULL) == (w > 24 || h > 12 ? kHouseBig : kHouseGood));
    }
  CHECK(Ask("B", NULL) == kHouseWall);
  // Every house of a real village lacks nothing but a light.
  OwVillage v = OwVillageAt(1234, OwNearestVillageStart(1234, 16));
  for (int i = 0; i < v.count; i++) {
    CHECK(OwHouseCheck(&edits, 1234, v.houses[i].left + 1, v.floor - 1, &room) == kHouseLight);
    CHECK(room.left == v.houses[i].left + 1 && room.right == v.houses[i].right - 1 && room.floor == v.floor);
  }
  for (int i = 0; i < kHouseAnswers; i++) CHECK(OwHouseNeeds(i)[0]);
  OwStoreFree(&edits);
  puts("ok");
  return 0;
}
