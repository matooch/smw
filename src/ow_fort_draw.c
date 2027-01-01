// Looks of the stronghold parts and fixtures (ticket 082). Original pixel art, one shape and one color per meaning:
// a round button is a switch, steel bars are a door, gold with a keyhole needs the key, a blue block follows a switch,
// an orange one runs out, a wooden crate can be pushed, a wheel is a valve. A dotted outline is a block that is not there now.
// Stronghold 2 (ticket 086a) has walls and a backdrop of its own, and mushroom caps: pink ones bounce, grey ones sleep.
// Stronghold 3 (ticket 086b) has blue walls, and water and a raft drawn to the pixel, between the rows they count in.
// Stronghold 4 (ticket 086c) is of pink and white brick, with clouds behind its windows. Blocks with a note come and go on a beat.
// Stronghold 5 (ticket 087a) is of boards and purple brick, and so dark that only the outlines of its parts show; the light of a
// lamp ends where the rules say it ends. Blocks with shut eyes are solid in the dark, those with a flame in the light.
// Stronghold 6 (ticket 087c) is of worn stone with dead ivy on its ledges. Its crushers have teeth and hang on chains; dust
// falls and a shadow grows on the floor before one comes down. Brass on the floor sinks under a weight.
// Stronghold 7 (ticket 087e) is of cool black basalt with ash on its ledges: only lava is orange. The wall is charred up to where
// the lava will stop, a dotted line of embers hangs in the column that starts it, and sparks mark the row it rises to next.
// The castle (ticket 089a) is of dark red brick under caps of riveted iron, with cool blue halls behind. Its gate has a lock for each
// key, in the color of its stronghold.
// The ghost houses (ticket 088a) are wooden, with a crooked roof and light in their windows. From outside their front hides the
// rooms, until someone on this screen goes in; inside they are of dark boards between brick columns, as dark as stronghold 5.
#include "ow_fort_draw.h"
#include <math.h>
#include "ow_mode.h"
#include "ow_level.h"
#include "ow_fort.h"
#include "ow_fort_game.h"
#include "ow_pocket_draw.h"
#include "ow_rng.h"
#include "ow_zones.h"
#include "util.h"

enum { kArtNone, kArtSwitch, kArtDoor, kArtLock, kArtBlock, kArtTimed, kArtCrate, kArtChest, kArtLantern, kArtWayOut, kArtPipe, kArtGate,
       kArtCap, kArtStalk, kArtCoin, kArtWall, kArtValve, kArtRoom, kArtBeat, kArtBean,
       kArtLamp, kArtShy, kArtGhost, kArtHatch, kArtPortrait, kArtPlate, kArtGreat, kArtTravel, kArtBell, kArtNote };

#define RGB(r, g, b) (uint16_t)(0x8000 | (r) | (g) << 5 | (b) << 10)

// Shared colors. Lower case is dark, upper case light.
static uint16_t Color(char c) {
  switch (c) {
  case 'k': return RGB(3, 3, 5);
  case 's': return RGB(9, 11, 15);
  case 'S': return RGB(17, 20, 25);
  case 'W': return RGB(29, 30, 31);
  case 'o': return RGB(11, 6, 3);
  case 'O': return RGB(20, 12, 5);
  case 'T': return RGB(27, 19, 9);
  case 'y': return RGB(20, 13, 1);
  case 'Y': return RGB(31, 25, 4);
  case 'L': return RGB(31, 31, 19);
  case 'r': return RGB(17, 3, 3);
  case 'R': return RGB(31, 8, 5);
  case 'g': return RGB(2, 13, 4);
  case 'G': return RGB(8, 27, 9);
  case 'b': return RGB(4, 9, 22);
  case 'B': return RGB(9, 20, 31);
  case 'C': return RGB(21, 29, 31);
  case 'a': return RGB(18, 7, 0);
  case 'A': return RGB(31, 17, 2);
  case 'v': return RGB(13, 5, 20);
  case 'V': return RGB(23, 12, 30);
  default: return 0;
  }
}

static const char *const kSwitch[16] = {  // R, r: the button.
  "kkkkkkkkkkkkkkkk", "kSSSSSSSSSSSSSSk", "kSsssssssssssssk", "kSssskkkkkkssssk",
  "kSsskRRRRRRksssk", "kSskRRWWRRRRkssk", "kSkRRWWRRRRRRksk", "kSkRRWRRRRRRRksk",
  "kSkRRRRRRRRRRksk", "kSkRRRRRRRRRrksk", "kSkrRRRRRRRrrksk", "kSskrRRRRRrrkssk",
  "kSsskrrrrrrksssk", "kSssskkkkkkssssk", "kSsssssssssssssk", "kkkkkkkkkkkkkkkk",
};
static const char *const kValve[2][16] = {{  // Turned back, turned on.
  "......kkkk......", "...kkkRRRRkkk...", "..kRRRrrrrRRRk..", ".kRRrkkkkkkrRRk.",
  ".kRrRRk..kRRrRk.", ".kRkrRRkkRRrkRk.", "kRrk.kRRRRk.krRk", "kRrk..kRWRk.krRk",
  "kRrk..kRRrk.krRk", "kRrk.kRRRRk.krRk", ".kRkrRRkkRRrkRk.", ".kRrRRk..kRRrRk.",
  ".kRRrkkkkkkrRRk.", "..kRRRrrrrRRRk..", "...kkkRRRRkkk...", "......kkkk......",
}, {
  "......kkkk......", "...kkkRRRRkkk...", "..kRRRrRRrRRRk..", ".kRRrkkRRkkrRRk.",
  ".kRrk.kRRk.krRk.", ".kRk..kRRk..kRk.", "kRrkkkkRRkkkkrRk", "kRRRRRRRWRRRRRRk",
  "kRRRRRRRRrRRRRRk", "kRrkkkkRRkkkkrRk", ".kRk..kRRk..kRk.", ".kRrk.kRRk.krRk.",
  ".kRRrkkRRkkrRRk.", "..kRRRrRRrRRRk..", "...kkkRRRRkkk...", "......kkkk......",
}};
static const char *const kDoor[2][16] = {{  // Lower, upper.
  "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kkkkkkkkkkkkkkkk",
  "kSSSSSSSSSSSSSSk", "kssssssssssssssk", "kkkkkkkkkkkkkkkk", "kSsk.kSsk.kSsk.k",
  "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k",
  "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", ".kk...kk...kk...", ".kk...kk...kk...",
}, {
  "kkkkkkkkkkkkkkkk", "kSSSSSSSSSSSSSSk", "kSWSSSSSSSSSSWSk", "kssssssssssssssk",
  "kkkkkkkkkkkkkkkk", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k",
  "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k",
  "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k", "kSsk.kSsk.kSsk.k",
}};
static const char *const kLock[2][16] = {{
  "kOYYYYYYYYYYYYok", "kOYYYkkkkkkYYYok", "kOYYkkLLLLkkYYok", "kOyykkkkkkkkyyok",
  "kOOOykkkkkkyOOok", "kOOOyykkkkyyOOok", "kOOOyykkkkyyOOok", "kOOOyyykkyyyOOok",
  "kOOOyyyyyyyyOOok", "kOOOOOOOOOOOOOok", "kOToOOToOOToOOok", "kOToOOToOOToOOok",
  "kyYYYYYYYYYYYYyk", "kyyyyyyyyyyyyyyk", "kOOOOOOOOOOOOOok", "kkkkkkkkkkkkkkkk",
}, {
  "kkkkkkkkkkkkkkkk", "kOOOOOOOOOOOOOok", "kyYYYYYYYYYYYYyk", "kyyyyyyyyyyyyyyk",
  "kOToOOToOOToOOok", "kOToOOToOOToOOok", "kOToOOToOOToOOok", "kOToOOToOOToOOok",
  "kOToOOToOOToOOok", "kOToOOToOOToOOok", "kOOOOYYYYYYOOOok", "kOOOYYkkkkYYOOok",
  "kOOYYkkOOkkYYOok", "kOOYkkOOOOkkYOok", "kOYYYYYYYYYYYYok", "kOYYYYYYYYYYYYok",
}};
static const char *const kBlock[16] = {
  "kkkkkkkkkkkkkkkk", "kCCCCCCCCCCCCCBk", "kCBBBBBBBBBBBBbk", "kCBWWBBBBBBWWBbk",
  "kCBWBBBBBBBBWBbk", "kCBBBBBBBBBBBBbk", "kCBBBBbbbbBBBBbk", "kCBBBbbbbbbBBBbk",
  "kCBBBbbbbbbBBBbk", "kCBBBBbbbbBBBBbk", "kCBBBBBBBBBBBBbk", "kCBWBBBBBBBBWBbk",
  "kCBWWBBBBBBWWBbk", "kCBBBBBBBBBBBBbk", "kBbbbbbbbbbbbbbk", "kkkkkkkkkkkkkkkk",
};
static const char *const kTimed[16] = {  // An hourglass.
  "kkkkkkkkkkkkkkkk", "kYYYYYYYYYYYYYAk", "kYAAAAAAAAAAAAak", "kYAkkkkkkkkkkAak",
  "kYAAkLLLLLLkAAak", "kYAAAkLLLLkAAAak", "kYAAAAkLLkAAAAak", "kYAAAAAkkAAAAAak",
  "kYAAAAAkkAAAAAak", "kYAAAAkLLkAAAAak", "kYAAAkLLLLkAAAak", "kYAAkLLLLLLkAAak",
  "kYAkkkkkkkkkkAak", "kYAAAAAAAAAAAAak", "kAaaaaaaaaaaaaak", "kkkkkkkkkkkkkkkk",
};
static const char *const kBeat[16] = {  // M, m: its beat's color.
  ".kkkkkkkkkkkkkk.", "kMWMMMMMMMMMMMmk", "kWMMMMMMMMMMMMmk", "kMMMMMkkkkkkMMmk",
  "kMMMMMkWWWWkMMmk", "kMMMMMkWkkWkMMmk", "kMMMMMkWkkWkMMmk", "kMMMMMkWkkWkMMmk",
  "kMMkkkkWkkkWkMmk", "kMkWWWWWkWWWkMmk", "kMkWWWWkkWWWkMmk", "kMMkkkkMMkkkMMmk",
  "kMMMMMMMMMMMMMmk", "kMMMMMMMMMMMMMmk", "kmmmmmmmmmmmmmmk", ".kkkkkkkkkkkkkk.",
};
static const char *const kCrate[16] = {
  "oooooooooooooooo", "oTTTTTTTTTTTTTTo", "oToooooooooooOTo", "oTooTTooooTTooTo",
  "oToTTTOooOTTToTo", "oToTTTTOOTTTToTo", "oTooOTTTTTTOooTo", "oToooOTTTTOoooTo",
  "oToooOTTTTOoooTo", "oTooOTTTTTTOooTo", "oToTTTTOOTTTToTo", "oToTTTOooOTTToTo",
  "oTooTTooooTTooTo", "oTOoooooooooooTo", "oTTTTTTTTTTTTTTo", "oooooooooooooooo",
};
static const char *const kShy[16] = {
  ".kkkkkkkkkkkkkk.", "kVVVVVVVVVVVVVvk", "kVWVVVVVVVVVVVvk", "kVVVVVVVVVVVVVvk",
  "kVVVVVVVVVVVVVvk", "kVVVVVVVVVVVVVvk", "kVkVVVkVkVVVkVvk", "kVVkkkVVVkkkVVvk",
  "kVVVVVVVVVVVVVvk", "kVVVVVVVVVVVVVvk", "kVVVVVkkkVVVVVvk", "kVVVVVVVVVVVVVvk",
  "kVVVVVVVVVVVVVvk", "kVVVVVVVVVVVVVvk", "kvvvvvvvvvvvvvvk", ".kkkkkkkkkkkkkk.",
};
static const char *const kGhostBlock[16] = {
  ".kkkkkkkkkkkkkk.", "kLLLLLLLLLLLLLYk", "kLWLLLLLLLLLLLYk", "kLLLLLLAALLLLLYk",
  "kLLLLLLAALLLLLYk", "kLLLLLAARALLLLYk", "kLLLLLARRALLLLYk", "kLLLLAARRAALLLYk",
  "kLLLLARRRRALLLYk", "kLLLLARYYRALLLYk", "kLLLLARYYRALLLYk", "kLLLLLARRALLLLYk",
  "kLLLLLLLLLLLLLYk", "kLLLLLLLLLLLLLYk", "kYYYYYYYYYYYYYyk", ".kkkkkkkkkkkkkk.",
};
static const char *const kLamp[16] = {  // F: the flame's glass.
  ".......kk.......", "......kYYk......", ".....kYYYYk.....", "....kkkkkkkk....",
  "...kFFFFFFFFk...", "...kFFFLLFFFk...", "...kFFLLLLFFk...", "...kFFLLLLFFk...",
  "...kFFLLLLFFk...", "...kFFFLLFFFk...", "....kFFFFFFk....", "....kkkkkkkk....",
  ".....kyyyyk.....", "......kYYk......", ".....kyYYyk.....", ".....kkkkkk.....",
};
static const char *const kHatch[2][16] = {{  // Lower, upper; q, Q: its frame.
  "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq",
  "qQkOooOooOoYYkQq", "qQkOooOooOoYYkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq",
  "qQkkkkkkkkkkkkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq",
  "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkkkkkkkkkkkkQq",
}, {
  "....qqqqqqqq....", "..qqQQQQQQQQqq..", ".qQQQkkkkkkQQQq.", ".qQkkOooOookkQq.",
  "qQQkooOooOoOkQQq", "qQkOooOooOooOkQq", "qQkkkkkkkkkkkkQq", "qQkOooOooOooOkQq",
  "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq",
  "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq", "qQkOooOooOooOkQq",
}};
static const char *const kPortrait[16] = {  // q, Q: its frame. e: its eyes.
  "qqqqqqqqqqqqqqqq", "qQQQQQQQQQQQQQQq", "qQkkkkkkkkkkkkQq", "qQkbbbOOOObbbkQq",
  "qQkbbOOOOOObbkQq", "qQkbOTTTTTTObkQq", "qQkbOTeTTeTObkQq", "qQkbOTeTTeTObkQq",
  "qQkbbTTTTTTbbkQq", "qQkbbTkkkkTbbkQq", "qQkbbbTTTTbbbkQq", "qQkbvvvTTvvvbkQq",
  "qQkvvvvvvvvvvkQq", "qQkkkkkkkkkkkkQq", "qQQQQQQQQQQQQQQq", "qqqqqqqqqqqqqqqq",
};
static const char *const kBoo[16] = {
  "................", ".....kkkkkk.....", "...kkWWWWWWkk...", "..kWWWWWWWWWWk..",
  "..kWWWWWWWWWWWk.", ".kWWWkkWWkkWWWk.", ".kWWWkkWWkkWWWk.", "kSWWWkkWWkkWWWWk",
  "kSWWWWWWWWWWWWWk", "kSWWrrrrrrrWWWWk", ".kSWrWrWrWrWWWk.", ".kSWWrRRRrWWWWk.",
  "..kSWWrrrWWWWk..", "...kSSWWWWWkk...", "....kkSSSkk.....", "......kkk.......",
};
static const char *const kChest[2][16] = {{  // Shut, open.
  "................", "................", "................", "..kkkkkkkkkkkk..",
  ".kTTTTTTTTTTTTk.", ".kTOOOOYYOOOOok.", ".kTOOOOYYOOOOok.", ".kTOOOOYYOOOOok.",
  ".kyyyyYYYYyyyyk.", ".kkkkkYkkYkkkkk.", ".kTOOOYkkYOOOok.", ".kTOOOYYYYOOOok.",
  ".kTOOOOOOOOOOok.", ".kTOOOOOOOOOOok.", ".kooooooooooook.", ".kkkkkkkkkkkkkk.",
}, {
  "................", ".kkkkkkkkkkkkkk.", ".kTOOOOYYOOOOok.", ".kooooooooooook.",
  ".kkkkkkkkkkkkkk.", ".kkkkkkkkkkkkkk.", ".kkkkkkkkkkkkkk.", ".kkkkkkkkkkkkkk.",
  ".kyyyyYYYYyyyyk.", ".kTOOOOOOOOOOok.", ".kTOOOOOOOOOOok.", ".kTOOOOOOOOOOok.",
  ".kTOOOOOOOOOOok.", ".kTOOOOOOOOOOok.", ".kooooooooooook.", ".kkkkkkkkkkkkkk.",
}};
static const char *const kLantern[16] = {  // F: the light.
  "......kkkk......", ".....kSSSSk.....", "....kssssssk....", "....kkkkkkkk....",
  "....kFFFFFFk....", "....kFFLLFFk....", "....kFLLLLFk....", "....kFLLLLFk....",
  "....kFFLLFFk....", "....kkkkkkkk....", ".....kssssk.....", "......kSsk......",
  "......kSsk......", "......kSsk......", ".....kSSssk.....", "....kkkkkkkk....",
};
static const char *const kWayOut[2][16] = {{  // Lower, upper; the arrow says it leads out.
  "OTGGGGGWWGGGGGoO", "OTGGGGWWWWGGGGoO", "OTGGGWWWWWWGGGoO", "OTGGWWWWWWWWGGoO",
  "OTGGGGGWWGGGGGoO", "OTGGGGGWWGGGGGoO", "OTGGGGGWWGGGGGoO", "OTGGGGGGGGGGGGoO",
  "OTGGGGGGGGGGGGoO", "OTGGGGGGGGGGGGoO", "OTgGGGGGGGGGGgoO", "OTggGGGGGGGGggoO",
  "OTgggGGGGGGgggoO", "OTggggggggggggoO", "OTggggggggggggoO", "OOOOOOOOOOOOOOOO",
}, {
  "................", "................", "................", "................",
  "................", "................", "....OOOOOOOO....", "...OTTTTTTTTO...",
  "..OTTooooooooO..", ".OTTogggggggooO.", ".OToggGGGGGGgoO.", "OTTogGGGGGGGGooO",
  "OTogGGGGGGGGGGoO", "OTgGGGGGGGGGGGoO", "OTGGGGGGGGGGGGoO", "OTGGGGGGGGGGGGoO",
}};
static const char *const kPipe[16] = {
  "kkkkkkkkkkkkkkkk", "kGWWGGGGGGGGggkk", "kGWWGGGGGGGGgggk", "kGWWGGGGGGGGgggk",
  "kGWWGGGGGGGGgggk", "kggggggggggggggk", "kkkkkkkkkkkkkkkk", ".kGWGGGGGGGggggk",
  ".kGWGGGGGGGgggk.", ".kGWGGGGGGGgggk.", ".kGWGGGGGGGgggk.", ".kGWGGGGGGGgggk.",
  ".kGWGGGGGGGgggk.", ".kGWGGGGGGGgggk.", ".kGWGGGGGGGgggk.", ".kGWGGGGGGGgggk.",
};

static const char *const kBell[16] = {  // In a wooden frame.
  "kkkkkkkkkkkkkkkk", "kTTTTTTTTTTTTTTk", "kOOOOOOkkOOOOOOk", "kkkkkkkYYkkkkkkk",
  ".kOk..kYYk..kOk.", ".kOk.kYLYyk.kOk.", ".kOk.kYLYyk.kOk.", ".kOkkYLYYYykkOk.",
  ".kOkkYLYYYykkOk.", ".kOkkYLYYYykkOk.", ".kOkYYLYYYyykOk.", ".kOkkkkkkkkkkOk.",
  ".kOk...ky.k.kOk.", ".kOk...kk...kOk.", "kTOok......kTOok", "kkkkk......kkkkk",
};

static const char *const kNote[16] = {  // Pinned to the wall.
  "................", "................", "...kkkkkkkkkk...", "...kWWWRRWWWk...",
  "...kWWWrrWWSk...", "...kWWWWWWWSk...", "...kWkkWkkWSk...", "...kWWWWWWWSk...",
  "...kWkkkWkWSk...", "...kWWWWWWWSk...", "...kWkWkkkWSk...", "...kWWWWWWkkk...",
  "...kWWWWWWkSk...", "...kSSSSSSkk....", "...kkkkkkkk.....", "................",
};

// ---- Stronghold 2.

// Pixel (x, y) of a cap, 32 x 16. `dip`: rows it is pressed down.
uint16_t OwCapPixel(int x, int y, bool awake, int dip) {
  static const uint8_t curve[16] = {9, 7, 5, 4, 3, 3, 2, 2, 1, 1, 1, 0, 0, 0, 0, 0};
  static const uint8_t spots[][3] = {{8, 6, 7}, {17, 4, 8}, {25, 7, 5}};  // Middle, and radius squared.
  int end = x < 16 ? x : 31 - x, top = curve[end] + dip;
  if (y < top)
    return 0;
  if (y > 11) {  // The gills.
    if (end < 3 || (y == 15 && end < 5))
      return 0;
    bool line = end == 3 || y == 15;
    if (awake)
      return line ? RGB(12, 5, 8) : x % 4 == 1 || y == 12 ? RGB(20, 13, 13) : RGB(30, 25, 20);
    return line ? RGB(4, 4, 7) : x % 4 == 1 || y == 12 ? RGB(8, 8, 12) : RGB(14, 14, 18);
  }
  if (y == top || y == 11 || !end)
    return awake ? RGB(11, 1, 7) : RGB(4, 4, 8);
  for (int i = 0; i < 3; i++) {
    int dx = x - spots[i][0], dy = y - spots[i][1] - dip, d = dx * dx + dy * dy;
    if (d <= spots[i][2])
      return awake ? (dx + dy > 2 ? RGB(27, 21, 20) : RGB(31, 30, 26)) : dy == 0 ? RGB(5, 5, 9) : RGB(18, 18, 23);  // Asleep: shut eyes.
  }
  int shade = y - top < 3 && x < 22 ? 2 : y > 8 || x > 27 ? 0 : 1;
  static const uint16_t on[] = {RGB(21, 3, 13), RGB(29, 8, 17), RGB(31, 18, 23)}, off[] = {RGB(8, 8, 13), RGB(12, 12, 18), RGB(17, 17, 23)};
  return awake ? on[shade] : off[shade];
}

static uint16_t StalkPixel(int x, int wy) {  // x from the middle of the cap.
  if (x < -4 || x > 3)
    return 0;
  if (x == -4 || x == 3)
    return RGB(9, 5, 10);
  return (wy & 31) < 2 ? RGB(15, 9, 13) : x < -1 ? RGB(27, 23, 21) : x < 2 ? RGB(21, 16, 18) : RGB(15, 11, 15);
}

static uint16_t CoinPixel(int u, int v, uint32_t clock) {  // It turns.
  static const uint8_t wide[4] = {5, 4, 1, 4}, curve[7] = {0, 0, 0, 1, 1, 2, 4};
  int half = wide[clock / 8 & 3], dx = u < 8 ? 7 - u : u - 8, dy = v < 8 ? 7 - v : v - 8, w = dy < 7 ? half - curve[dy] * half / 5 : -1;
  if (dx > w)
    return 0;
  return dx == w || dy == 6 ? RGB(13, 7, 1) : dx < 1 && half > 1 ? RGB(24, 15, 1) : u < 8 ? RGB(31, 31, 18) : RGB(31, 25, 4);
}

// Teal bricks with a pink skin of fungus on every ledge. mask: 1 open above, 2 below, 4 left, 8 right.
static uint16_t WallPixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, bx = (x + (y >> 3 & 1) * 8) & 15, by = y & 7;
  uint32_t h = OwHash3(86, (x + (y >> 3 & 1) * 8) >> 4, y >> 3);
  if (mask & 1) {
    int drip = 4 + (OwHash3(87, x >> 1, y >> 4) % 5 == 0) * 2;
    if (v < drip)
      return v == 0 ? RGB(31, 25, 28) : v == drip - 1 ? RGB(13, 3, 11) : v == 1 ? RGB(31, 17, 23) : RGB(27, 9, 18);
  }
  if ((mask & 4 && u == 0) || (mask & 8 && u == 15) || (mask & 2 && v == 15))
    return RGB(1, 3, 5);
  if ((mask & 4 && u == 1) || (mask & 8 && u == 14) || (mask & 2 && v == 14))
    return RGB(13, 24, 23);
  int k = by == 7 || bx == 15 ? -3 : by == 0 || bx == 0 ? 3 : (int)(h % 3) - 1;
  if (!mask)
    return RGB(4 + k / 2, 8 + k / 2, 10 + k / 2);  // Deep inside: quiet, so that the rooms stand out.
  return RGB(6 + k, 14 + k, 15 + k);
}

// ---- Stronghold 3.

// Blocks of blue crystal, with a bright edge where they meet the room.
static uint16_t CrystalPixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, bx = (x + (y >> 4 & 1) * 8) & 15;
  if ((mask & 1 && v < 3) || (mask & 2 && v > 13) || (mask & 4 && u < 2) || (mask & 8 && u > 13)) {
    if ((mask & 1 && !v) || (mask & 2 && v == 15) || (mask & 4 && !u) || (mask & 8 && u == 15))
      return RGB(1, 3, 9);
    return mask & 1 && v == 1 ? RGB(26, 31, 31) : RGB(13, 24, 29);
  }
  uint32_t h = OwHash3(91, (x + (y >> 4 & 1) * 8) >> 4, y >> 4);
  int k = v == 15 || bx == 15 ? -3 : v == 0 || bx == 0 ? 3 : abs(bx - 7) + abs(v - 7) == 5 ? 2 : bx + v < 14 ? 1 : 0;
  k += (int)(h & 1);
  return mask ? RGB(6 + k, 11 + k, 21 + k) : RGB(4 + k / 2, 7 + k / 2, 14 + k / 2);
}

static uint16_t RaftPixel(int x, int y) {  // Planks on three barrels, 48 x 16.
  if (y < 5)
    return y == 4 || (y && x % 12 == 11) ? RGB(9, 5, 2) : y == 0 ? RGB(31, 25, 14) : RGB(25, 17, 7);
  int u = x & 15, v = y - 5;
  if (u < 1 || u > 14 || v > 9 || ((u < 3 || u > 12) && (v < 1 || v > 8)))
    return 0;
  return u == 1 || u == 14 || v == 9 ? RGB(5, 3, 3) : u == 4 || u == 11 ? RGB(17, 19, 22) : v < 3 ? RGB(25, 10, 5) : RGB(18, 6, 4);
}

static uint16_t Wet(uint16_t c) {
  return RGB(((c & 31) * 5 + 3 * 3) >> 3, ((c >> 5 & 31) * 5 + 14 * 3) >> 3, ((c >> 10 & 31) * 5 + 27 * 3) >> 3);
}

// The surface with its ripples, and what is under it, over the color `c`.
static uint16_t Water(OwFortLook look, int x, int y, uint32_t clock, uint16_t c) {
  static const int8_t ripple[8] = {0, 0, 1, 1, 1, 0, 0, -1};
  int depth = (y & 15) - look.water - ripple[(x + (int)(clock / 6)) >> 2 & 7];
  if (depth < 0)
    return c;
  if (depth < 2)
    return depth ? RGB(12, 24, 31) : RGB(25, 31, 31);
  int sy = y + (int)(clock / 3);
  uint32_t h = OwHash3(92, x >> 5, sy >> 5);
  int dx = (x & 31) - 4 - (int)(h & 15), dy = (sy & 31) - 4 - (int)(h >> 4 & 15), d = dx * dx + dy * dy;
  if (h >> 9 & 1 && depth > 8 && (d == 4 || d == 5))
    return RGB(17, 27, 31);
  return Wet(c);
}

static uint16_t SunkenBackdrop(int x, int y) {
  int bx = (x + (y >> 4 & 1) * 16) & 31, col = x >= 0 ? x % 160 : 159 - (-1 - x) % 160;
  if (col < 26) {  // Pillars.
    int edge = IntMin(col, 25 - col);
    return edge == 0 ? RGB(1, 3, 8) : edge < 3 ? RGB(5, 10, 18) : (col + (y >> 5) * 3) % 8 == 0 ? RGB(3, 6, 13) : RGB(4, 8, 15);
  }
  int light = ((x + y / 2) & 127) < 22 ? 2 : 0;  // Light from above.
  return (y & 15) == 15 || bx == 31 ? RGB(1 + light, 3 + light, 8 + light) : RGB(2 + light, 5 + light, 11 + light);
}

// ---- Stronghold 4.

static bool Cloudy(int number) { return number == 4 || number == kOwNest; }  // Cloud bricks, open sky and lifts.

// Pink bricks between white ones, with cloud on every ledge.
static uint16_t CloudBrickPixel(int mask, int x, int y) {
  static const uint8_t puff[16] = {5, 6, 6, 7, 7, 6, 5, 4, 4, 5, 6, 6, 6, 5, 4, 4};
  int u = x & 15, v = y & 15, bx = (x + (y >> 3 & 1) * 8) & 15, by = y & 7;
  if (mask & 1 && v < puff[u])
    return v == 0 ? RGB(18, 20, 28) : v < 3 ? RGB(31, 31, 31) : v == puff[u] - 1 ? RGB(20, 18, 27) : RGB(27, 27, 31);
  if ((mask & 4 && !u) || (mask & 8 && u == 15) || (mask & 2 && v == 15))
    return RGB(9, 4, 12);
  uint32_t h = OwHash3(94, (x + (y >> 3 & 1) * 8) >> 4, y >> 3);
  int k = by == 7 || bx == 15 ? -5 : by == 0 || bx == 0 ? 2 : (int)(h & 1);
  if (!mask)
    return RGB(18 + k / 2, 11 + k / 2, 18 + k / 2);
  return h % 5 == 0 ? RGB(28 + k / 2, 26 + k / 2, 28 + k / 2) : RGB(27 + k / 2, 16 + k, 20 + k);
}

static uint16_t LiftPixel(int x, int y) {  // A cloud, 48 x 16, flat enough to stand on.
  static const int8_t puffs[][3] = {{7, 8, 7}, {17, 8, 8}, {30, 8, 8}, {40, 8, 7}, {24, 9, 6}};  // Middle and radius.
  bool in = false, core = false;
  for (int i = 0; i < 5; i++) {
    int dx = x - puffs[i][0], dy = y - puffs[i][1], d = dx * dx + dy * dy, r = puffs[i][2];
    in |= d <= r * r, core |= d <= (r - 1) * (r - 1);
  }
  if (!in)
    return 0;
  if (!core)
    return RGB(7, 9, 19);
  if ((x == 19 || x == 28) && y > 5 && y < 10)
    return RGB(5, 5, 10);  // Eyes.
  return y > 11 ? RGB(18, 22, 30) : y > 9 ? RGB(25, 28, 31) : RGB(31, 31, 31);
}

uint16_t OwBridgePixel(int x, int y, int n) {
  static const uint8_t puff[16] = {2, 1, 1, 0, 0, 0, 0, 1, 1, 2, 1, 0, 0, 0, 1, 1};
  int end = x < n * 16 - 1 - x ? x : n * 16 - 1 - x, top = puff[x & 15] + (end < 4 ? 4 - end : 0), low = 13 - puff[(x + 5) & 15] - (end < 4 ? 4 - end : 0);
  if (y < top || y > low)
    return 0;
  return y == top || y == low || !end ? RGB(7, 9, 19) : y > low - 3 ? RGB(18, 22, 30) : y > low - 5 ? RGB(25, 28, 31) : RGB(31, 31, 31);
}

static uint16_t CloudBackdrop(int x, int y, uint32_t clock) {
  int px = x + (int)(clock / 10), cell = px >> 6, row = y >> 5;
  uint32_t h = OwHash3(95, cell, row);
  int mx = (px & 63) - 22 - (int)(h & 15), my = (y & 31) - 18 - (int)(h >> 4 & 3);
  if (h >> 8 & 1)
    for (int i = -1; i <= 1; i++) {
      int dx = mx - i * 10, r = i ? 6 : 9;
      if (my <= 0 && dx * dx + my * my <= r * r)
        return my > -3 ? RGB(13, 18, 28) : RGB(16, 21, 30);
    }
  return (y & 127) < 64 ? RGB(9, 14, 26) : ((x ^ y) & 1) && (y & 127) > 119 ? RGB(9, 14, 26) : RGB(10, 15, 27);
}

// ---- Stronghold 5.

static uint16_t Dim(uint16_t c) { return RGB((c & 31) * 2 / 5, (c >> 5 & 31) * 2 / 5, IntMin((c >> 10 & 31) * 3 / 5 + 1, 31)); }

static bool Bright(OwFortLook look, int x, int y) {
  int dx = (x & 15) - look.lamp_x, dy = (y & 15) - look.lamp_y;
  return look.light == 2 || (look.light && dx * dx + dy * dy <= 86 * 86);
}

// Purple bricks behind boards, with a beam along every ledge.
static uint16_t ManorPixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, bx = (x + (y >> 3 & 1) * 8) & 15, by = y & 7;
  if (mask & 1 && v < 5)
    return v == 0 ? RGB(28, 20, 13) : v == 4 ? RGB(6, 3, 5) : (x & 31) == 31 ? RGB(9, 5, 4) : v == 1 ? RGB(24, 16, 9) : RGB(19, 12, 7);
  if ((mask & 4 && u < 3) || (mask & 8 && u > 12))
    return u == 0 || u == 15 ? RGB(24, 16, 10) : u == 2 || u == 13 ? RGB(6, 3, 5) : RGB(17, 10, 7);
  if (mask & 2 && v > 13)
    return v == 15 ? RGB(6, 3, 5) : RGB(18, 11, 7);
  int k = by == 7 || bx == 15 ? -4 : by == 0 || bx == 0 ? 2 : (int)(OwHash3(96, (x + (y >> 3 & 1) * 8) >> 4, y >> 3) % 3) - 1;
  return mask ? RGB(14 + k, 9 + k, 18 + k) : RGB(6 + k / 2, 4 + k / 2, 9 + k / 2);
}

// Striped paper over a dado, and windows with a moon that cannot be there.
static uint16_t ManorBackdrop(int x, int y) {
  int px = x & 127, py = y % 160, wx = px - 64, wy = py - 60;
  if (wx >= -14 && wx < 14 && wy >= -(abs(wx * 2 + 1) > 18 ? 22 - (abs(wx) - 9) * 2 : 24) && wy < 22) {
    if (wx == -14 || wx == 13 || wy == 21 || wx == 0 || wx == -1 || wy == -2)
      return RGB(9, 6, 8);
    int mx = wx - 5, my = wy + 11;
    return mx * mx + my * my < 18 ? RGB(27, 27, 22) : RGB(8, 10, 20);
  }
  if (py > 143)
    return py == 144 ? RGB(15, 10, 9) : (x & 15) == 0 ? RGB(5, 3, 5) : RGB(10, 7, 8);
  return (x & 31) < 2 ? RGB(13, 9, 15) : (x & 31) < 16 ? RGB(10, 7, 13) : RGB(9, 6, 12);
}

uint16_t OwBooPixel(int x, int y, bool left) { return (unsigned)x < 16 && (unsigned)y < 16 ? Color(kBoo[y][left ? x : 15 - x]) : 0; }

// ---- The ghost houses.

static const uint8_t kHouseInk[kOwHouses][2][3] = {{{17, 12, 13}, {9, 9, 17}}, {{12, 15, 14}, {15, 7, 11}}, {{14, 11, 18}, {7, 13, 14}}, {{9, 14, 12}, {11, 17, 7}}, {{18, 13, 9}, {12, 8, 14}}};  // Boards and shingles, a house each.
static uint16_t Shade(const uint8_t *c, int k) { return RGB(IntMax(0, IntMin(31, c[0] + k)), IntMax(0, IntMin(31, c[1] + k)), IntMax(0, IntMin(31, c[2] + k))); }

// Boards upright, with nails, and a beam along every ledge.
static uint16_t HouseWallPixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, b = x & 7;
  if (mask & 1 && v < 5)
    return v == 0 ? RGB(24, 19, 15) : v == 4 ? RGB(4, 3, 5) : (x & 31) == 31 ? RGB(7, 5, 5) : v == 1 ? RGB(20, 15, 11) : RGB(15, 11, 9);
  if ((mask & 4 && u < 2) || (mask & 8 && u > 13))
    return u == 0 || u == 15 ? RGB(20, 15, 12) : RGB(6, 4, 6);
  if (mask & 2 && v > 13)
    return v == 15 ? RGB(4, 3, 5) : RGB(15, 11, 9);
  uint32_t h = OwHash3(188, x >> 3, 0);
  int k = b == 7 ? -4 : b == 0 ? 2 : (int)(h % 3) - 1, seam = (y + (int)(h >> 4 & 63)) & 63;
  k += seam == 0 ? -4 : seam == 3 && (b == 2 || b == 5) ? 4 : (y / 3 + (int)(h >> 8)) % 11 == 0 && b > 1 && b < 6 ? -1 : 0;
  return mask ? RGB(11 + k, 8 + k, 10 + k) : RGB(5 + k / 2, 4 + k / 2, 6 + k / 2);
}

// Ghost house. Lancet windows, leaded panes and folded curtains.
static uint16_t HallBack(int x, int h) {
  int u = ((x % 96) + 96) % 96 - 48, a = abs(u);
  if (a < 22 && h > 20 && h < 124 - a - a * a / 28) {
    if (a > 18 || h < 24 || h > 119 - a - a * a / 28) return RGB(2, 1, 4);
    if (a < 2 || ((h + u) & 15) == 0 || ((h - u) & 15) == 0) return RGB(4, 4, 8);
    return h > 70 ? RGB(7, 8, 13) : RGB(5, 6, 10);
  }
  if (a < 36 && a > 29 - abs(h - 46) / 5)
    return (a + h / 10) % 6 < 3 ? RGB(6, 3, 7) : RGB(4, 2, 6);
  return (x & 15) ? RGB(3, 2, 5) : RGB(2, 1, 4);
}

// Boards between brick columns, and in every other bay a tall window with the moon behind a branch.
static uint16_t HouseBackdrop(int x, int y) {
  int px = x & 127, py = y % 160, wx = px - 72, wy = py - 64;
  if (px < 20) {  // A column, on a foot and under a capital.
    int row = y >> 3, bx = (x + (row & 1) * 6) % 12;
    if (px == 0 || px == 19) return RGB(4, 3, 5);
    int k = px < 5 ? 1 : px > 14 ? -2 : 0;
    return (y & 7) == 7 || bx == 0 ? RGB(6 + k, 4 + k, 5 + k) : RGB(12 + k + (int)(OwHash3(189, bx < 0, row) % 2), 7 + k, 7 + k);
  }
  int half = 17, top = abs(wx * 2 + 1) > 22 ? -30 + (abs(wx) - 10) : -32;
  if (OwHash3(190, x >> 7, y / 160) & 1 && wx >= -half && wx < half && wy >= top && wy < 34) {
    if (wx < -half + 3 || wx >= half - 3 || wy < top + 3 || wy > 30) return RGB(13, 9, 10);
    if (wx == 0 || wx == -1 || wy == 0) return RGB(9, 6, 8);
    int mx = wx - 5, my = wy + 16, twig = wx + 12 + (wy + 20) / 3;
    if (abs(twig - (wy > -8 ? 4 : 0)) < 2 && wy > -24) return RGB(3, 3, 7);
    return mx * mx + my * my < 30 ? RGB(29, 29, 24) : mx * mx + my * my < 60 ? RGB(13, 15, 24) : RGB(6, 8, 17);
  }
  int ray = wx + wy / 3 - 24;  // The moonlight that falls in.
  int k = OwHash3(190, x >> 7, y / 160) & 1 && wy >= 34 && ray > -half && ray < half ? 3 : 0;
  if (py > 140) return py == 141 ? RGB(13 + k, 9 + k, 9 + k) : (x & 15) == 0 ? RGB(4, 3, 5) : RGB(9 + k, 6 + k, 7 + k);
  return (x & 15) == 15 ? RGB(5, 4, 6) : (x & 15) == 0 ? RGB(10 + k, 8 + k, 10 + k) : RGB(8 + k, 6 + k, 8 + k);
}

// How high the roof is over the sheet's column of pixels, and which of its parts that is: 1 and 2 the gables, 3 the turret.
static int RoofTop(int px, int py, int *part) {
  static const struct { int x, half, high, lean; } gable[] = {{168, 206, 118, -14}, {486, 178, 96, 18}};
  int best = 0;
  *part = 0;
  for (int i = 0; i < 2; i++) {
    int up = IntMax(0, -py), dx = abs(px - gable[i].x - gable[i].lean * up / gable[i].high), top = gable[i].high - dx * gable[i].high / gable[i].half;
    top += (gable[i].half - dx) * dx / (gable[i].half * 5);  // It sags.
    if (top > best) best = top, *part = i + 1;
  }
  int dx = px - 330 - IntMax(0, -py) / 12;  // The turret leans, too.
  int top = abs(dx) < 34 ? 132 : 0, hat = abs(dx) < 46 ? 128 + (46 - abs(dx)) * 58 / 46 : 0;
  if (hat > top && -py >= 128 - 4) top = hat;
  if (top > best && -py > best) best = top, *part = 3;
  return best;
}

// A window: 28 wide, `high` high, about (0, 0), hung a little crooked. The light flickers, and now and then somebody looks out.
static uint16_t WindowPixel(int dx, int dy, int high, uint32_t h, uint32_t clock, bool big) {
  int half = big ? 18 : 14;
  dy += ((int)(h & 3) - 1) * dx / 14;
  if (dx < -half || dx >= half || dy < -high / 2 || dy >= high / 2 + 4) return 0;
  if (dy >= high / 2) return dy == high / 2 ? RGB(24, 19, 15) : RGB(9, 7, 8);  // Its sill.
  if (dx < 3 - half || dx >= half - 3 || dy < 3 - high / 2) return dx == -half || dy == -high / 2 ? RGB(24, 19, 15) : RGB(13, 10, 10);
  if ((h >> 4) % 5 == 0) {  // Boarded up.
    int a = abs(dy - dx / 2 - 6), b = abs(dy + dx / 3 + 5);
    return a < 4 || b < 4 ? (a == 3 || b == 3 ? RGB(6, 4, 4) : RGB(17, 12, 8)) : RGB(3, 3, 6);
  }
  bool pane = dx == 0 || dx == -1 || dy == 0 || dy == -1;
  if ((h >> 4) % 5 == 1) return pane ? RGB(9, 7, 8) : dx + dy < -6 ? RGB(7, 9, 15) : RGB(4, 5, 10);  // Dark.
  if (pane) return RGB(14, 9, 5);
  uint32_t turn = clock / 320 + (h >> 8);
  if (turn % 7 == 0) {  // A Boo goes by behind it.
    int bx = dx + 8 - ((int)(clock % 320) / 6 - 26), by = dy + 9 + (clock / 16 & 1);
    if ((unsigned)bx < 16 && (unsigned)by < 16 && kBoo[by][bx] != '.') return kBoo[by][bx] == 'k' && by > 3 && by < 12 && bx > 3 && bx < 12 ? RGB(28, 21, 9) : RGB(9, 6, 5);
  }
  int glow = (clock / 7 + h) % 13 == 0 ? -2 : 0, d = (dx * dx + dy * dy) / 40;
  return RGB(31 + glow, IntMax(16, 27 + glow - d), IntMax(4, 12 + glow - d));
}

static const int16_t kHouseWindow[6] = {76, 164, 270, 372, 482, 582};  // On both floors.
static uint32_t WindowHash(int number, int n, int floor) { return OwHash3(193, n + 8 * floor, number) & 0x7ffffff; }

// The front of the house, its roof, its porch and what holds it up. x, y: pixels from the sheet's corner. 0: the sky.
static uint16_t HousePixel(int number, int px, int py, uint32_t clock) {
  if (number == kOwWreck) {
    // A timber hull with two rows of portholes, on the same footings as the houses.
    if (py < 0) return 0;
    if (px >= 0 && px < 640 && py < 320) {
      int dx = (px & 63) - 32, dy = (py % 160) - 80, r = dx * dx + dy * dy;
      if (r < 16 * 16) return r < 12 * 12 ? SunkenBackdrop(px, py) : WallPixel(1, px, py);
      if ((py & 15) < 3 || (px & 63) < 6 || (px + py / 3) % 128 < 9) return HouseWallPixel(4, px, py);
      return HouseBackdrop(px, py);
    }
    number = kOwHouse + 2;
  }
  if (number == kOwLookout) {
    // Stone battlements over timber bays, on the same porch and footings as the houses.
    if (py < 0) {
      if (px < 0 || px >= 640 || py < -32 || (py < -12 && (px & 31) >= 18)) return 0;
      return WallPixel(1, px, py + 32);
    }
    if (px >= 0 && px < 640 && py < 320) {
      if (px < 32 || px >= 608 || py >= 288 || (py & 127) < 14) return WallPixel(1, px, py);
      if ((px & 63) < 10 || (px + py) % 64 < 6) return HouseWallPixel(4, px, py);
      return HouseBackdrop(px, py);
    }
    number = kOwHouse;
  }
  const uint8_t *board = kHouseInk[number - kOwHouse][0], *tile = kHouseInk[number - kOwHouse][1];
  enum { kWide = 640, kFloor = 304, kGround = 368, kPorch = -kFortApron * 16 };
  uint16_t c;
  if (py >= 320) {  // Pillars of brick in the dark under the floor; under the porch a lattice.
    if (px < kPorch - 48 || px >= kWide || py >= kGround) return 0;
    if (px < kPorch) {  // The step.
      int v = py - 336;
      return v >= 0 && v < 7 ? (v == 0 ? Shade(board, 9) : v == 6 || (px & 15) == 15 ? Shade(board, -8) : Shade(board, 3)) : v >= 7 && (unsigned)(px - kPorch + 48) % 44 < 4 ? Shade(board, -5) : 0;
    }
    if (py < 326) return py == 325 ? RGB(3, 2, 4) : Shade(board, -4);
    int pillar = (px + 128) % 96;
    if (pillar < 18)
      return pillar == 0 || pillar == 17 ? RGB(4, 3, 4) : (py & 7) == 7 || (pillar + (py >> 3 & 1) * 5) % 10 == 0 ? RGB(8, 5, 5) : pillar < 5 ? RGB(18, 10, 9) : pillar > 13 ? RGB(11, 6, 7) : RGB(15, 8, 8);
    if (px < 0) return (px + py) % 14 < 2 || (px - py + 1024) % 14 < 2 ? Shade(board, -7) : RGB(3, 3, 6);
    return py > kGround - 4 + (px * 7 >> 4 & 1) ? RGB(4, 4, 6) : RGB(3, 3, 6);
  }
  if (px < 0 && py >= 190) {  // The porch.
    int slope = 196 + (px - kPorch) / -16 + 8;
    if (px < kPorch - 10) return 0;
    if (py >= kFloor) return px < kPorch ? 0 : py == kFloor ? Shade(board, 10) : py < kFloor + 6 ? ((px & 31) == 31 ? Shade(board, -6) : Shade(board, 4)) : py == kFloor + 6 ? RGB(3, 2, 4) : Shade(board, -4);
    if (py >= slope && py < 224) {
      int v = py - slope;
      return py == 223 ? RGB(3, 3, 6) : py > 218 ? Shade(board, 2) : v == 0 ? Shade(tile, 9) : ((px + (v / 6 & 1) * 6) % 12 == 0 || v % 6 == 5) ? Shade(tile, -4) : Shade(tile, v % 6 == 0 ? 4 : 0);
    }
    if (py < 224) return 0;
    int post = (px - kPorch) % 60;
    if (post < 7) return post == 0 ? Shade(board, 7) : post == 6 ? Shade(board, -8) : Shade(board, 1);
    if (py >= 280) return py < 284 ? (py == 280 ? Shade(board, 7) : Shade(board, -1)) : (px & 7) < 2 ? Shade(board, -4) : RGB(5, 4, 7);
    if (py < 230 && (px & 15) < 12) return Shade(board, -5);  // A torn fringe under its eaves.
    return 0;
  }
  if (py >= 0 && (px < 0 || px >= kWide)) {
    return 0;
  }
  int part, top = RoofTop(px, py, &part);
  if (py < 0) {
    int stack = px - 560 - (-py) / 14;  // The chimney.
    if (-py > top) {
      if (stack >= 0 && stack < 26 && -py < 122) return -py > 114 ? (stack == 0 ? RGB(20, 12, 11) : RGB(13, 7, 8)) : (py & 7) == 0 || (stack + (py >> 3 & 1) * 5) % 10 == 0 ? RGB(8, 5, 5) : stack < 7 ? RGB(17, 9, 9) : RGB(13, 7, 7);
      return -py < 192 && abs(px - 346) < 2 && -py > 150 ? RGB(6, 6, 9) : 0;  // The spire.
    }
    if (part == 3 && -py < 128) {  // The turret's room, with a round window.
      int dx = px - 330 - (-py) / 12;
      if (-py > 34 && (c = WindowPixel(dx, py + 92, 40, 0x12, clock, false))) return c;
      return abs(dx) > 30 ? Shade(board, dx < 0 ? 6 : -7) : (-py) % 8 == 0 ? Shade(board, -6) : (-py) % 8 == 7 ? Shade(board, 4) : Shade(board, 0);
    }
    static const int attic[] = {158, 500};
    if (part && part < 3) {
      int dx = px - attic[part - 1], dy = py + (part == 1 ? 50 : 40), r = dx * dx + dy * dy;
      if (r < 15 * 15) return r > 12 * 12 ? Shade(board, 6) : dx == 0 || dy == 0 ? RGB(14, 9, 5) : RGB(31, 25 - r / 30, 9);
      if (r < 17 * 17) return RGB(4, 3, 5);
    }
    int edge = top + py, v = -py + (int)(OwHash3(191, px / 9, part) % 3), row = v / 9, u = (px + (row & 1) * 6 + 1200) % 12;
    if (edge < 3) return Shade(tile, 11);
    if (edge < 5) return Shade(tile, -5);
    if (OwHash3(192, (px + (row & 1) * 6 + 1200) / 12, row) % 23 == 0) return RGB(4, 3, 6);  // Shingles that are gone.
    int half = part == 3 ? 338 : part == 1 ? 168 : 486;
    return v % 9 == 0 || u == 0 ? Shade(tile, -5) : Shade(tile, (v % 9 == 8 ? 4 : 0) + (px < half ? 2 : -2));
  }
  // The front: boards that sag between their posts.
  static const int post[] = {0, 210, 424, 632};
  for (int i = 0; i < 4; i++)
    if ((unsigned)(px - post[i]) < 8) return px == post[i] ? Shade(board, 8) : px == post[i] + 7 ? Shade(board, -9) : Shade(board, 2);
  if (py < 12) return py > 9 ? RGB(3, 3, 5) : py == 0 ? Shade(board, 7) : Shade(board, -3);  // The shade of the eaves.
  if (py >= 156 && py < 170) return py == 156 ? Shade(board, 9) : py == 169 ? RGB(4, 3, 5) : (px & 63) == 63 ? Shade(board, -6) : Shade(board, 3);
  if (px >= 8 && px < 34 && py >= 236 && py < kFloor) {  // The way in, from the side.
    return px > 30 || py < 240 ? Shade(board, 6) : px > 28 || py < 242 ? RGB(4, 3, 4) : RGB(18 - (px - 8) / 2, 11 - (px - 8) / 3, 5);
  }
  for (int i = 0; i < 12; i++) {
    int n = i / 2, floor = i & 1, dx = px - kHouseWindow[n], dy = py - (floor ? 238 : 82);
    if (abs(dx) > 34) continue;
    if ((c = WindowPixel(dx, dy, 58, WindowHash(number, n, floor), clock, true))) return c;
    int leaf = abs(dx) - 20;  // Its shutters; some hang.
    uint32_t h = OwHash3(194, n * 2 + (dx > 0), floor);
    dy += h % 3 == 0 ? leaf : 0;
    if (h % 5 && leaf >= 0 && leaf < 12 && dy >= -29 && dy < 29)
      return leaf == 0 || leaf == 11 || dy == -29 || dy == 28 ? Shade(tile, -5) : (dy & 3) == 0 ? Shade(tile, 5) : Shade(tile, 0);
  }
  int bay = px < 210 ? 0 : px < 424 ? 1 : 2, sag = (px - post[bay]) * (post[bay + 1] - px) / (bay == 1 ? 1900 : 2800), v = (py - sag + 64) % 10, row = (py - sag + 64) / 10;
  uint32_t h = OwHash3(195, (px + row * 37) >> 6, row);
  if (((px + row * 37) & 63) == 0) return Shade(board, -7);
  if (h % 29 == 0) return v == 0 ? RGB(3, 2, 4) : RGB(5, 4, 6);  // A board that is gone.
  return v == 0 ? Shade(board, -7) : v == 9 ? Shade(board, 4) : Shade(board, (int)(h >> 5 & 3) - 2 - (v < 2));
}

// ---- Stronghold 6.

// Big worn blocks, chipped at the edges, with dead ivy hanging from every ledge.
static uint16_t RuinPixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, row = y >> 4, bx = (x + (row & 1) * 16) & 31;
  uint32_t h = OwHash3(97, (x + (row & 1) * 16) >> 5, row);
  if (mask & 1) {
    int ivy = 2 + (int)(OwHash3(98, x >> 1, row) % 7) * (OwHash3(99, x >> 4, row) % 3 == 0);
    if (v < ivy)
      return v == 0 ? RGB(20, 18, 9) : (x + v) % 3 ? RGB(13, 11, 5) : RGB(9, 7, 4);
    if (v == ivy)
      return RGB(5, 4, 4);
    if (v < ivy + 2)
      return RGB(23, 21, 18);
  }
  if ((mask & 4 && !u) || (mask & 8 && u == 15) || (mask & 2 && v == 15))
    return RGB(4, 3, 4);
  if ((mask & 4 && u == 1) || (mask & 2 && v == 14))
    return RGB(21, 19, 17);
  int k = v == 15 || bx == 31 ? -5 : v == 0 || bx == 0 ? 3 : v > 12 || bx > 28 ? -2 : (int)(h % 3) - 1;
  if (h >> 4 & 1 && abs(bx - 8 - (int)(h >> 6 & 7) - v / 3 - (v & 2)) < 1 && v > 2 && v < 13)
    k = -4;  // A crack.
  return mask ? RGB(16 + k, 14 + k, 13 + k) : RGB(8 + k / 2, 7 + k / 2, 7 + k / 2);
}

// A dim wall with arches, a red evening behind some of them, chains and torches.
static uint16_t RuinBackdrop(int x, int y, uint32_t clock) {
  int px = x & 127, py = y % 160, ax = abs(px * 2 - 127) / 2, ay = py - 58;
  uint32_t h = OwHash3(100, x >> 7, y / 160);
  int top = ax < 24 ? -(ax < 8 ? 30 : ax < 14 ? 27 : ax < 19 ? 22 : 14) : 99;
  if (ay >= top && ay < 60) {
    if (ay < top + 3 || ax > 20 || ay > 56)
      return RGB(12, 10, 10);
    if (h & 1)
      return (ay & 15) == 15 || ((px + (ay >> 4 & 1) * 8) & 15) == 0 ? RGB(4, 3, 4) : RGB(6, 5, 6);  // Bricked up.
    if (px % 10 < 2)
      return RGB(3, 3, 5);
    return ay < -8 ? RGB(9, 5, 11) : ay < 12 ? RGB(14, 6, 10) : ay < 30 ? RGB(19, 9, 8) : ay - 34 > (int)(OwHash3(101, x >> 3, 0) % 12) ? RGB(5, 3, 6) : RGB(23, 13, 7);
  }
  if (px < 4 && py < 70 + (int)(h >> 3 & 31))  // Chains.
    return y % 6 < 4 ? (px == 1 || px == 2) && y % 6 > 0 && y % 6 < 3 ? RGB(4, 3, 4) : RGB(11, 10, 11) : px == 1 || px == 2 ? RGB(8, 7, 8) : RGB(8, 7, 7);
  int tx = px - 24, ty = py - 84;
  if (abs(tx) < 4 && ty >= -8 && ty < 10) {
    int lick = (int)(clock / 6 + x / 128) & 3;
    if (ty < 0 && abs(tx) <= (ty + 9) / 3 && ty > -8 + (lick & 1))
      return ty > -4 && abs(tx) < 2 ? RGB(31, 30, 16) : lick & 2 ? RGB(31, 18, 3) : RGB(29, 14, 2);
    if (ty >= 0 && abs(tx) < (ty < 3 ? 3 : 2))
      return ty < 3 ? RGB(15, 13, 12) : RGB(12, 7, 4);
  }
  int glow = tx * tx + (ty + 4) * (ty + 4) < 500 ? 3 : tx * tx + (ty + 4) * (ty + 4) < 1100 ? 1 : 0, bx = (x + (y >> 4 & 1) * 16) & 31;
  int k = (y & 15) == 15 || !bx ? -2 : 0;
  return RGB(8 + k + glow, 7 + k + glow / 2, 7 + k);
}

// 32 x 32: an iron block with a face, and teeth below.
static uint16_t CrusherPixel(int x, int y, bool awake) {
  int side = x < 16 ? x : 31 - x;
  if (y >= 26) {
    int t = x % 8, half = (31 - y) / 2 + 1, d = abs(t * 2 - 7) / 2;
    return d > half ? 0 : d == half ? RGB(4, 4, 6) : t < 4 ? RGB(28, 28, 29) : RGB(17, 18, 21);
  }
  if (!side || !y || y == 25)
    return RGB(3, 3, 5);
  if (side < 4 || y < 4 || y > 21) {  // A rim with rivets.
    if (side == 2 && (y == 2 || y == 23))
      return RGB(30, 29, 26);
    return y == 1 || x == 1 ? RGB(25, 25, 27) : y == 24 || x == 30 || side == 3 || y == 3 || y == 22 ? RGB(7, 8, 11) : RGB(16, 17, 20);
  }
  int brow = 8 + (side - 6) * -1 / 3 + (awake ? 2 : 0);
  if (side >= 7 && side <= 12 && y >= 9 && y <= 14) {
    if (y <= brow + (side > 9))
      return RGB(4, 3, 5);
    return awake ? (side > 9 && y > 11 ? RGB(31, 28, 9) : RGB(30, 9, 3)) : y == 12 ? RGB(4, 3, 5) : RGB(11, 10, 12);
  }
  if (y >= 17 && y <= 19 && side >= 7)
    return y == 18 && x % 4 ? RGB(24, 23, 21) : RGB(4, 3, 5);
  return x + y < 24 ? RGB(15, 13, 14) : x + y > 42 ? RGB(9, 8, 10) : RGB(12, 11, 12);
}

// What there is to see of a crusher in its column and beside its foot, or 0. x, y: from its left and top edge.
static uint16_t PressPixel(OwFortLook look, int x, int y, uint32_t clock) {
  int act = look.press - 1, floor = look.floor, v = y & 15, u = x & 15, fx = u - look.lift_x;
  if (act == kFortCrushWarn)
    fx += clock & 2 ? 1 : -1;
  int fy = v - look.lift_y, side = fx < 0 ? -1 - fx : fx - 32;
  if ((unsigned)fx < 32 && (unsigned)fy < 32) {
    uint16_t c = CrusherPixel(fx, fy, act != kFortCrushUp);
    if (c)
      return c;
  }
  if (fy < 0 && (fx == 7 || fx == 8 || fx == 23 || fx == 24))  // Its chains.
    return (fy & 3) == 3 ? RGB(6, 6, 8) : RGB(18, 18, 20);
  int up = floor - v;  // 1: the lowest row over the floor.
  if (act == kFortCrushDown && up > 0 && up < 9 && look.lift_y + 32 >= floor && side >= 0 && side < 14) {
    uint32_t h = OwHash3(102, (fx + 64) >> 2, up >> 1);
    return (h + clock / 4) % 5 < 2 ? RGB(22, 20, 17) : 0;
  }
  if (act == kFortCrushWarn && fy >= 30 && (unsigned)fx < 32 && ((y - (int)clock * 2) & 15) == (int)(OwHash3(103, x, 0) & 15) && x % 3 == 0)
    return RGB(23, 21, 18);
  if ((act == kFortCrushWarn || act == kFortCrushFall) && (up == 1 || up == 2) && (unsigned)fx < 32 && ((fx + v) & 1 || act == kFortCrushFall))
    return RGB(2, 1, 3);
  return 0;
}

static uint16_t PlatePixel(int x, int y, bool down) {  // Brass, in a frame of stone.
  int top = down ? 14 : 11;
  if (y == 15 || ((x == 0 || x == 15) && y > 12))
    return RGB(4, 4, 6);
  if (y < top || x < 1 || x > 14)
    return 0;
  return y == top ? (down ? RGB(12, 26, 12) : RGB(31, 27, 12)) : y == top + 1 && !down ? RGB(24, 16, 4) : down ? RGB(5, 15, 7) : RGB(15, 9, 3);
}

static uint16_t BeanPixel(int part, int x, int y) {
  int u = x & 15, v = y & 15;
  if (part == 1) {  // The stem winds, with a lighter side.
    static const int8_t wind[16] = {0, 0, 1, 1, 2, 2, 2, 1, 1, 0, 0, -1, -1, -1, -1, 0};
    int dx = u - 7 - wind[v];
    if (v > 5 && v < 9 && u > 11)
      return v == 7 ? RGB(14, 27, 6) : RGB(3, 12, 3);  // A thorn of a leaf.
    return dx < -4 || dx > 4 ? 0 : dx == -4 || dx == 4 ? RGB(2, 9, 3) : dx < -1 ? RGB(15, 28, 7) : (y + dx) % 8 == 0 ? RGB(4, 14, 4) : RGB(8, 21, 5);
  }
  int left = (part - 2) * 16 + u, drop = left < 8 ? 4 - left / 2 : 0, low = 7 + (left % 12 < 6 ? left % 6 : 5 - left % 6) / 2;
  if (v < drop || v > low)
    return 0;
  return v == drop || v == low ? RGB(2, 9, 3) : v == drop + 1 ? RGB(20, 31, 10) : v == 4 ? RGB(5, 16, 4) : RGB(10, 24, 6);
}

// ---- Stronghold 7.

// Black basalt in upright blocks, with a pale skin of ash on every ledge and dull red deep in its joints.
static uint16_t CitadelPixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, col = x >> 3, by = (y + (int)(OwHash3(104, col, 0) & 3) * 6) & 31, bx = x & 7;
  uint32_t h = OwHash3(105, col, (y + (int)(OwHash3(104, col, 0) & 3) * 6) >> 5);
  if (mask & 1) {
    int ash = 3 + (int)(OwHash3(106, x >> 1, y >> 4) % 3);
    if (v < ash)
      return v == 0 ? RGB(27, 27, 28) : v == ash - 1 ? RGB(11, 11, 14) : RGB(20, 20, 22);
  }
  if ((mask & 4 && !u) || (mask & 8 && u == 15) || (mask & 2 && v == 15))
    return RGB(2, 2, 4);
  if ((mask & 4 && u == 1) || (mask & 8 && u == 14) || (mask & 2 && v == 14))
    return RGB(16, 16, 20);
  int k = !bx || !by ? -4 : bx == 1 || by == 1 ? 3 : bx > 5 || by > 28 ? -1 : (int)(h % 3) - 1;
  if (!mask)
    return k == -4 && h % 5 == 0 ? RGB(8, 2, 3) : RGB(4 + k / 2, 4 + k / 2, 6 + k / 2);
  return RGB(9 + k, 9 + k, 12 + k);
}

// Black pillars before a dark red deep, with thin far falls of lava too dim to be taken for the real one.
static uint16_t CitadelBackdrop(int x, int y, uint32_t clock) {
  int px = x & 127, py = y & 127, sy = y + (int)(clock / 4);
  uint32_t spark = OwHash3(107, x >> 5, sy >> 5);
  int dx = (x & 31) - 4 - (int)(spark & 15) - ((sy >> 3) & 1), dy = (sy & 31) - (int)(spark >> 4 & 31);
  if (px < 30) {  // A pillar, with rings.
    int edge = IntMin(px, 29 - px);
    if (py < 10)
      return py == 9 || !edge ? RGB(3, 2, 4) : py == 0 ? RGB(12, 9, 11) : RGB(8, 6, 8);
    if (edge < 3)
      return edge ? RGB(5, 3, 5) : RGB(3, 2, 4);
    return px < 9 ? RGB(9, 6, 8) : px % 7 == 0 ? RGB(5, 3, 5) : RGB(7, 4, 6);
  }
  if (spark >> 10 & 1 && !dx && !dy)
    return RGB(19, 9, 5);
  if (px > 74 && px < 82 && OwHash3(108, x >> 7, 0) % 3) {
    int flow = (y - (int)(clock / 2)) & 15;
    return px == 75 || px == 81 ? RGB(9, 3, 4) : flow < 5 + (px & 3) ? RGB(13, 5, 4) : RGB(11, 4, 4);
  }
  int far = 40 + (int)(OwHash3(109, x >> 4, 0) % 9) * 5 - abs((x & 15) - 8);  // Rock hanging in the distance.
  return py < far ? RGB(6, 3, 5) : py < far + 2 ? RGB(9, 4, 5) : ((x ^ y) & 1) && py > 96 ? RGB(9, 3, 4) : RGB(7, 2, 4);
}

// The lava with its glow, and its marks on the wall, over the color `c`; `wall` where that is bare wall.
static uint16_t Lava(OwFortLook look, int x, int y, uint32_t clock, uint16_t c, bool wall) {
  static const int8_t swell[16] = {0, 0, 0, 1, 1, 2, 2, 2, 1, 1, 0, 0, 0, -1, -1, 0};
  int v = y & 15, u = x & 15, depth = v - look.lava - swell[(x + (int)(clock / 5)) >> 1 & 15];
  bool runs = look.heat & 1, soon = look.heat & 2;
  if (depth >= 0) {
    if (depth < 3)
      return depth == 0 ? RGB(31, 31, 21) : depth == 1 ? RGB(31, 27, 8) : RGB(31, 20, 3);
    int sx = x + (int)(clock / 7), sy = y - (int)(clock / 9);
    uint32_t h = OwHash3(110, sx >> 4, sy >> 3);
    int bx = (sx & 15) - 3 - (int)(h & 7), by = (sy & 7) - 3, r = bx * bx + by * by * 3;
    if (h >> 5 & 1 && r < 14)
      return r > 7 ? RGB(31, 17, 3) : RGB(31, 25, 7);
    if ((x + y * 2 + (int)(clock / 6)) % 23 < 5 && depth > 6)
      return RGB(21, 5, 2);
    return depth < 14 ? RGB(30, 12, 2) : RGB(26, 8, 2);
  }
  if (depth > -9 && (!wall || (x + y) % 2 || depth > -5))  // Its light on what is just over it.
    c = RGB(IntMin((c & 31) + 10 + depth, 31), IntMin((c >> 5 & 31) + (9 + depth) / 2, 31), c >> 10 & 31);
  if (!wall)
    return c;
  if (runs && v - look.next >= 0 && v - look.next < 2 && (u + (int)(clock / 4)) % 8 < (soon ? 6 : 3) && (!soon || clock & 4))
    return soon ? RGB(31, 29, 14) : RGB(28, 13, 4);
  if (soon && v > look.next && (OwHash3(111, x >> 1, (y + (int)clock) >> 2) & 31) == 0)
    return RGB(31, 24, 8);  // Sparks.
  if (v == look.mark || v == look.mark + 1)
    return u % 8 < 6 ? RGB(17, 15, 15) : RGB(9, 7, 8);
  if (look.heat & 4 && (u == 7 || u == 8) && (v & 7) < 4)
    return runs ? RGB(31, 14, 3) : (clock / 16 + v / 8) & 1 ? RGB(24, 11, 5) : RGB(16, 7, 5);
  return v > look.mark && ((x * 5 + y * 3) & 7) < 6 ? RGB((c & 31) / 2, (c >> 5 & 31) / 2, (c >> 10 & 31) / 2) : c;
}

// ---- The castle.

static const char *const kCrest[14] = {  // A horned mask, drawn twice as large. e: its eyes.
  "W..............W", "WS............SW", "WSs..........sSW", ".WSs.kkkkkk.sSW.", "..WSkSSSSSSkSs..", "...kSWWSSSSsk...", "...kSkkSSkksk...",
  "...kSekSSkesk...", "...kSSSSSSSsk...", "....kSSkkSsk....", "....kSkkkksk....", ".....kWkkWk.....", ".....kSSssk.....", "......kkkk......",
};
static const uint8_t kLockAt[7][2] = {{24, 62}, {28, 46}, {40, 34}, {56, 30}, {72, 34}, {84, 46}, {88, 62}};
static const uint16_t kLockColor[7] = {RGB(10, 27, 8), RGB(31, 14, 24), RGB(7, 17, 31), RGB(22, 30, 31), RGB(23, 13, 31), RGB(25, 24, 22), RGB(31, 15, 3)};

// How far a pixel is inside an arch of this half width, whose curve ends at row 56: below 0 outside.
static int Arch(int dx, int v, int half) {
  int dy = 56 - v, a = abs(dx);
  if (dy <= 0)
    return half - a;
  return half - (int)ceilf(sqrtf(a * a + dy * dy));
}

static uint16_t LockPixel(OwFortLook look, int i, int dx, int dy, uint32_t clock) {
  int d = dx * dx + dy * dy, t = look.floor - kGateFirst - i * kGateTurn;
  bool lit = look.state >> i & 1, turned = look.open || (look.floor && t >= 0);
  uint16_t color = kLockColor[i];
  if (d > 52)
    return lit && ((dx + dy) & 1) && d < (turned ? 110 : 82 + (int)(clock / 8 + i & 3) * 6) ? color : 0;
  if (d > 40)
    return RGB(3, 2, 4);
  if (d > 26)
    return !lit ? (dx + dy < -2 ? RGB(15, 15, 19) : RGB(9, 9, 12)) : look.floor && t >= 0 && t < 10 ? RGB(31, 31, 31) : color;
  int hx = turned ? dy : dx, hy = turned ? dx : dy;  // The hole goes over on its side.
  if (hx * hx + (hy + 2) * (hy + 2) < 5 || (hx >= -1 && hx <= 0 && hy >= 0 && hy < 5))
    return !lit ? RGB(2, 1, 3) : turned ? RGB(31, 31, 24) : RGB(6, 3, 2);
  if (!lit)
    return dx + dy < -4 ? RGB(13, 13, 17) : dx + dy > 4 ? RGB(6, 6, 9) : RGB(9, 9, 13);
  return dx + dy < -4 ? RGB(31, 31, 19) : dx + dy > 4 ? RGB(20, 13, 1) : RGB(31, 25, 4);
}

// One leaf, u from the left edge of the whole gate: planks under two iron bands, the locks and the crest.
static uint16_t LeafPixel(OwFortLook look, int u, int v, uint32_t clock) {
  bool plain = look.row;
  for (int i = 0; i < 7 && !plain; i++) {
    int dx = u - kLockAt[i][0], dy = v - kLockAt[i][1];
    uint16_t c = abs(dx) < 11 && abs(dy) < 11 ? LockPixel(look, i, dx, dy, clock) : 0;
    if (c)
      return c;
  }
  if ((unsigned)(u - 40) < 32 && (unsigned)(v - 56) < 28) {
    char c = kCrest[(v - 56) >> 1][(u - 40) >> 1];
    if (c == 'e')
      return look.state == kOwAllKeys && !plain ? (clock & 32 ? RGB(31, 20, 4) : RGB(31, 11, 3)) : RGB(9, 9, 12);  // It wakes.
    if (c != '.')
      return Color(c);
  }
  for (int i = 0; i < 2; i++) {
    int b = v - (i ? 106 : 88);
    if ((unsigned)b < 9) {
      int r = (u + 6) % 14;
      if (b > 2 && b < 6 && r < 3)
        return b == 3 && r < 2 ? RGB(31, 31, 27) : r == 2 || b == 5 ? RGB(10, 10, 13) : RGB(23, 23, 25);
      return !b || b == 8 ? RGB(3, 2, 4) : b == 1 ? RGB(22, 23, 26) : b == 7 ? RGB(8, 8, 11) : RGB(14, 15, 18);
    }
  }
  int plank = u % 11, grain = (int)(OwHash3(120, u, v / 9) % 5) == 0;
  if (!plank)
    return RGB(5, 2, 2);
  int k = plank == 1 ? 4 : plank > 8 ? -2 : -grain;
  return plain ? RGB(12 + k, 9 + k, 8 + k) : RGB(17 + k, 6 + k / 2, 5 + k / 2);
}

static uint16_t GreatPixel(OwFortLook look, int u, int v, uint32_t clock) {
  int dx = u < 56 ? u - 56 : u - 55, out = Arch(dx, v, 56), in = Arch(dx, v, 45);
  if (out < 0)
    return 0;
  if (in < 0) {  // Dressed stone, with a golden edge.
    static const int8_t cut[7][2] = {{15, 4}, {13, 9}, {9, 13}, {3, 16}, {-9, 13}, {-13, 9}, {-15, 4}};
    int part = v >= 56 ? (v - 56) / 14 : 0, joint = v >= 56 && (v - 56) % 14 == 0;
    for (int i = 0; i < 7 && v < 56; i++) {
      int side = dx * cut[i][1] + (56 - v) * cut[i][0] * -1;
      part += side > 0;
      joint |= abs(side) < 9;
    }
    if (!out || joint)
      return RGB(3, 2, 4);
    if (in >= -3)
      return in == -1 ? RGB(13, 8, 1) : dx < 0 || v < 20 ? RGB(31, 27, 11) : RGB(23, 16, 3);
    int k = out < 3 ? (dx < 0 || v < 24 ? 6 : -3) : in > -5 ? -4 : (part & 1) * 2 - 1;
    return RGB(16 + k, 16 + k, 19 + k);
  }
  int open = look.open;
  if (u < 56 - open)
    return u + open == 55 ? RGB(3, 1, 2) : LeafPixel(look, u + open, v, clock);
  if (u >= 56 + open)
    return u - open == 56 ? RGB(24, 11, 9) : LeafPixel(look, u - open, v, clock);
  if (abs(dx) > open - 2)
    return RGB(3, 1, 2);
  // Behind it a long hall, with steps down here and a red light far away.
  int step = (v - 104) / 6, half = 10 + (v - 60) / 6;
  if (v >= 104)
    return (v - 104) % 6 == 0 ? RGB(15 - step, 9 - step, 10 - step) : RGB(8 - step, 5 - step, 7 - step);
  if (v > 60 && abs(dx) < half)
    return abs(dx) == half - 1 ? RGB(6, 2, 4) : (v & 7) == 0 ? RGB(9, 2, 4) : RGB(12 + (104 - v) / 8, 3 + (104 - v) / 12, 3);
  int far = dx * dx + (v - 62) * (v - 62);
  return far < 60 ? RGB(31, 19, 5) : far < 120 ? RGB(25, 9, 3) : far < 300 && ((dx + v) & 1) ? RGB(13, 4, 4) : (abs(dx) + v / 2) % 18 == 0 ? RGB(7, 4, 7) : RGB(4, 2, 5);
}

// The travel pipe, 32 x 48: a golden keyhole says where it leads.
static uint16_t TravelPixel(int u, int v) {
  int in = v < 15 ? 0 : 2, w = u - in, dx = u * 2 - 31, dy = v * 2 - 61, d = dx * dx + dy * dy;
  if (w < 0 || u > 31 - in || v < 0)
    return 0;
  if (w == 0 || u == 31 - in || v == 0 || v == 14)
    return RGB(0, 5, 3);
  if (d < 230) {
    if (d > 170) return RGB(4, 5, 2);
    if ((dx * dx + (dy + 5) * (dy + 5) < 22) || (abs(dx) < 3 && dy >= -4 && dy < 9)) return RGB(3, 3, 5);
    return dx + dy < -8 ? RGB(31, 31, 19) : dx + dy > 8 ? RGB(20, 13, 1) : RGB(31, 25, 4);
  }
  if (v == 15 || v == 16)
    return RGB(1, 9, 4);
  int band = w < 3 ? 1 : w < 6 ? 3 : w < 8 ? 2 : w < 17 ? 1 : w < 23 ? 0 : -1;
  if (v == 1)
    band++;
  return band >= 3 ? RGB(25, 31, 18) : band == 2 ? RGB(15, 29, 9) : band == 1 ? RGB(8, 24, 7) : band == 0 ? RGB(4, 18, 6) : RGB(2, 12, 5);
}

static uint16_t CastlePixel(int mask, int x, int y) {
  int u = x & 15, v = y & 15, bx = (x + (y >> 3 & 1) * 8) & 15, by = y & 7;
  if (mask & 1 && v < 6) {
    if (v > 1 && v < 4 && (u == 7 || u == 8))
      return v == 2 && u == 7 ? RGB(31, 31, 19) : v == 3 && u == 8 ? RGB(20, 13, 1) : RGB(31, 25, 4);
    return v == 0 || v == 5 ? RGB(3, 2, 4) : v == 1 ? RGB(26, 27, 29) : v == 4 ? RGB(9, 9, 12) : RGB(16, 17, 20);
  }
  if ((mask & 4 && !u) || (mask & 8 && u == 15) || (mask & 2 && v == 15))
    return RGB(3, 1, 3);
  if ((mask & 4 && u == 1) || (mask & 2 && v == 14))
    return RGB(25, 13, 10);
  if (mask & 8 && u == 14)
    return RGB(8, 3, 3);
  int k = by == 7 || bx == 15 ? -5 : by == 0 || bx == 0 ? 4 : (int)(OwHash3(121, (x + (y >> 3 & 1) * 8) >> 4, y >> 3) % 3) - 1;
  if (!mask)
    return RGB(8 + k / 2, 3 + k / 3, 4 + k / 3);
  return RGB(17 + k, 7 + k / 2, 6 + k / 2);
}

// The window in the last lantern room, 80 x 80: the battlements of the roof under a red sky, and his car over them.
static uint16_t RoofWindow(int x, int y, uint32_t clock) {
  int dx = x < 40 ? 39 - x : x - 40, dy = 40 - y, round = dy > 0 ? dx * dx + dy * dy : dx * dx;
  if (round > 39 * 39)
    return 0;
  if (round > 35 * 35 || y > 75)  // Its frame.
    return round > 38 * 38 || y == 79 ? RGB(3, 2, 4) : y > 75 ? RGB(18, 18, 21) : x < 40 ? RGB(22, 22, 25) : RGB(13, 13, 17);
  if (x % 20 == 0 || y % 24 == 23)
    return RGB(5, 4, 7);
  int wall = y - 56 - (x % 14 < 7 ? 0 : 6);
  if (wall >= 0)
    return !wall ? RGB(20, 11, 11) : (y & 7) == 7 || ((x + (y >> 3 & 1) * 6) % 12) == 0 ? RGB(5, 2, 4) : RGB(9, 4, 6);
  int sway = clock >> 4 & 31, cx = x - 28 - (sway < 16 ? sway : 31 - sway), cy = y - 30 - (clock >> 5 & 1);
  if (!(g_ow.story.bowser_beaten && OwBowserAway()) && cx * cx + cy * cy * 2 < 90)  // Two eyes and a grin.
    return cy < 0 && cy > -4 && (abs(cx) == 3 || abs(cx) == 4) ? RGB(31, 29, 20) : cy == 3 && abs(cx) < 6 ? RGB(28, 25, 18) : cy < -4 ? RGB(13, 13, 17) : RGB(6, 5, 9);
  int star = OwHash3(122, x >> 2, y >> 2) % 23 == 0 && !(x & 3) && !(y & 3);
  return star && y < 40 ? RGB(28, 20, 18) : y < 16 ? RGB(8, 3, 9) : y < 30 ? (((x ^ y) & 1) && y > 26 ? RGB(18, 7, 8) : RGB(13, 4, 9)) : y < 44 ? RGB(20, 8, 7) : RGB(27, 14, 6);
}

// High blue halls: pillars, long red banners with the crest, and torches.
static uint16_t CastleBackdrop(int x, int y, uint32_t clock) {
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, kFortCastle);
  x -= s->x * 16, y -= s->y * 16;
  if ((unsigned)(x - 165 * 16) < 80 && (unsigned)(y - 5 * 16) < 80) {
    uint16_t c = RoofWindow(x - 165 * 16, y - 5 * 16, clock);
    if (c)
      return c;
  }
  int px = (unsigned)x % 96, py = (unsigned)y % 240;
  if (px < 18) {
    int edge = IntMin(px, 17 - px);
    if (py < 44 || py > 212)  // Capital and foot.
      return py == 43 || py == 213 ? RGB(2, 2, 5) : py == 32 || py == 214 ? RGB(15, 17, 24) : RGB(10, 11, 17);
    return !edge ? RGB(2, 2, 5) : px < 4 ? RGB(14, 16, 23) : px < 7 ? RGB(11, 12, 18) : px < 13 ? RGB(9, 10, 15) : RGB(6, 7, 11);
  }
  int bx = px - 44, by = py - 46;
  if ((unsigned)bx < 28 && by >= -4 && by < 92 - abs(bx * 2 - 27) / 3) {
    int sway = by > 40 ? (int)(clock / 24 + x / 96 & 3) == 0 : 0, low = 92 - abs(bx * 2 - 27) / 3;
    if (by < 0)
      return by == -1 || by == -4 ? RGB(5, 3, 2) : RGB(24, 17, 5);
    if (!bx || bx == 27 || by >= low - 1)
      return RGB(5, 1, 3);
    if (bx < 3 || bx > 24 || by >= low - 4)
      return bx < 3 ? RGB(27, 20, 6) : RGB(18, 12, 3);
    char c = (unsigned)(bx - 6) < 16 && (unsigned)(by - 30) < 14 ? kCrest[by - 30][bx - 6] : '.';
    if (c != '.')
      return c == 'k' || c == 'e' ? RGB(7, 2, 3) : c == 's' ? RGB(18, 12, 3) : RGB(26, 19, 6);
    return (bx + sway) % 9 < 3 ? RGB(11, 2, 4) : (bx + sway) % 9 < 5 ? RGB(16, 4, 6) : RGB(14, 3, 5);
  }
  int tx = px - 84, ty = py - 122, glow = tx * tx + (ty + 4) * (ty + 4);
  if (abs(tx) < 4 && ty >= -8 && ty < 10) {
    int lick = (int)(clock / 6 + x / 96) & 3;
    if (ty < 0 && abs(tx) <= (ty + 9) / 3 && ty > -8 + (lick & 1))
      return ty > -4 && abs(tx) < 2 ? RGB(31, 30, 16) : lick & 2 ? RGB(31, 18, 3) : RGB(29, 14, 2);
    if (ty >= 0 && abs(tx) < (ty < 3 ? 4 : 2))
      return ty < 3 ? RGB(23, 17, 5) : RGB(11, 9, 9);
  }
  int row = y >> 4, k = (y & 15) == 15 || ((x + (row & 1) * 16) & 31) == 31 ? -2 : (y & 15) == 0 ? 1 : 0;
  int warm = glow < 260 ? 5 : glow < 620 ? 2 : 0;
  return RGB(5 + k + warm, 7 + k + warm / 2, 12 + k);
}

uint16_t OwFortBackdrop(OwFortLook look, int x, int y, uint32_t clock) {
  if (look.hall_height)
    return HallBack(x, look.hall_height - (y & 15));
  if (look.lot)
    return HousePixel(look.number, look.lot_x * 16 + (x & 15), look.lot_y * 16 + (y & 15), clock);
  if (look.outside)
    return 0;
  if (Cloudy(look.number))
    return CloudBackdrop(x, y, clock);
  if (look.number == kOwWreck)
    return Water(look, x, y, clock, HouseBackdrop(x, y));
  if (look.number == 3)
    return Water(look, x, y, clock, SunkenBackdrop(x, y));
  if (look.number == 5)
    return Bright(look, x, y) ? ManorBackdrop(x, y) : Dim(ManorBackdrop(x, y));
  if (look.number == kOwLookout) return HouseBackdrop(x, y);
  if (OwIsHouse(look.number))
    return Bright(look, x, y) ? HouseBackdrop(x, y) : Dim(HouseBackdrop(x, y));
  if (look.number == 6)
    return RuinBackdrop(x, y, clock);
  if (look.number == 8)  // Before its door is the cavern.
    return look.light == 3 ? OwPocketBackdrop(kBiomeIdLavaLayer, x, y) : look.lava != kFortDry ? Lava(look, x, y, clock, CastleBackdrop(x, y, clock), true) : Water(look, x, y, clock, Bright(look, x, y) ? CastleBackdrop(x, y, clock) : Dim(CastleBackdrop(x, y, clock)));
  if (look.number == 7)
    return look.lava == kFortDry ? CitadelBackdrop(x, y, clock) : Lava(look, x, y, clock, CitadelBackdrop(x, y, clock), true);
  if (look.number != 2)
    return OwPocketBackdrop(kBiomeIdCastleRuins, x, y);
  // Spores rise and sway.
  int t = (int)(clock / 5), sy = y + t;
  uint32_t h = OwHash3(88, x >> 5, sy >> 5);
  int dx = (x & 31) - 3 - (int)(h & 15) - ((t + (h >> 12)) >> 3 & 3), dy = (sy & 31) - (int)(h >> 4 & 31);
  if (h >> 9 & 1 && (dx >> 1) == 0 && (dy >> 1) == 0)
    return h >> 10 & 1 ? RGB(14, 27, 24) : RGB(28, 17, 25);
  // Two rows of giant mushrooms, far and farther.
  for (int far = 0; far < 2; far++) {
    int w = far ? 72 : 112, px = x + far * 41, py = y + far * 37, cell = px >= 0 ? px / w : -((w - 1 - px) / w);
    uint32_t c = OwHash3(89 + far, cell, py >> 7);
    int mx = px - cell * w - w / 2 - (int)(c % 17) + 8, my = (py & 127) - 24 - (int)(c >> 8 & 31), rx = far ? 20 : 34, ry = far ? 13 : 20;
    bool cap = my <= 0 && mx * mx * ry * ry + my * my * rx * rx <= rx * rx * ry * ry;
    if (cap || (my > 0 && abs(mx) < (far ? 4 : 6) + my / 24))
      return far ? RGB(6, 7, 13) : cap && my > -3 ? RGB(6, 9, 14) : RGB(8, 6, 15);
  }
  return RGB(5, 4, 11);
}

static bool Open(int f, int sx, int sy) {  // What lies outside the sheet is rock.
  const OwFortDef *d = OwFortDefAt(f);
  if ((unsigned)sx < d->w && (unsigned)sy < d->h)
    return d->map[sy][sx] != '#';
  if (d->number == 3 && sx < 0 && sy == d->entry - 6)
    return true;  // Over the well.
  if (d->number == kOwCastle && !(sx >= -kFortApron && sx < 0 && sy > d->entry - 6)) {  // It stands free in its cavern.
    const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
    return OwPassable(OwTileAt(s->x + sx, s->y + sy - g_ow.window_y0));
  }
  return OwFortRoomAt(f, sx, sy) == 0 && OwFortTile(&g_ow.forts, f, sx, sy) != kMatCastleStone;
}

// The front of a house is away while someone on this screen is in it.
static bool Inside(int f) {
  for (int slot = 0; slot < OwZoneSlots(); slot++) {
    const OwFortMan *m = &g_ow.forts.man[OwZonePlayer(slot)];
    if (m->fort == f + 1 && m->room) return true;
  }
  return false;
}

bool OwFortLitWindow(int x, int y) {
  int sx, sy, f = OwFortHouseAt(g_ow.seed, x, y, &sx, &sy) - 1;
  for (int n = 0; n < 6 && f >= 0 && (sy == 5 || sy == 14); n++)
    if (sx == kHouseWindow[n] / 16 && (WindowHash(OwFortDefAt(f)->number, n, sy == 14) >> 4) % 5 > 1) return !Inside(f);
  return false;
}

bool OwFortLookAt(int x, int y, OwFortLook *look) {
  *look = (OwFortLook){0};
  int sx, sy, push = 0, f = OwFortHouseAt(g_ow.seed, x, y, &sx, &sy) - 1;
  if (f >= 0 && sy < OwFortDefAt(f)->h + kLotLegs - 1 && (sx < 0 || sx >= OwFortDefAt(f)->w || (unsigned)sy >= OwFortDefAt(f)->h || !Inside(f))) {
    int tile = OwTileAt(x, y - g_ow.window_y0), entry = OwFortDefAt(f)->entry;
    if (tile != kMatAir && tile != kMatLedge && tile != kMatCastleStone && ((unsigned)sx >= OwFortDefAt(f)->w || (unsigned)sy >= OwFortDefAt(f)->h))
      return false;  // Someone has put it there.
    look->number = OwFortDefAt(f)->number, look->lot = look->outside = true, look->lot_x = sx, look->lot_y = sy, look->light = 2;
    look->water = look->raft = look->lava = look->lift_y = kFortDry;
    look->art = kArtRoom;
    if (sx == -2 && (sy == entry || sy == entry - 1))
      look->art = kArtWayOut, look->row = sy != entry, look->state = !g_ow.forts.save[f].checkpoint;
    else if (sy == entry && sx == -4)
      look->art = kArtLantern, look->state = 1;
    return true;
  }
  f = OwFortAt(g_ow.seed, x, y, &sx, &sy) - 1;
  if (f < 0 && OwCastlePipeAt(x, y)) {
    int left = g_ow.story.pipe_x, row = OwSurface2(g_ow.seed, left) - y;
    uint32_t since = g_ow.clock + 1 - g_ow.story.key_clock;
    if (!row)
      return false;
    look->art = kArtTravel, look->outside = true, look->raft = kFortDry, look->lift_x = (left - x) * 16, look->lift_y = (row - kCastlePipeHigh) * 16;
    look->state = g_ow.story.gate_open || since > 16 * kCastlePipeHigh * 4 ? 0 : 16 * kCastlePipeHigh - since / 4;
    return true;
  }
  if (f < 0) {
    int tile = OwTileAt(x, y - g_ow.window_y0);
    if ((tile != kMatStalk && tile != kMatCap) || !(look->state = OwFortBeanstalk(g_ow.seed, x, y)))
      return false;
    look->art = kArtBean, look->outside = true;
    return true;
  }
  const OwForts *s = &g_ow.forts;
  int number = OwFortDefAt(f)->number, entry = OwFortDefAt(f)->entry;
  look->number = number;
  look->water = look->raft = look->lava = look->lift_y = kFortDry;
  bool dark = number == 5 || OwIsHouse(number);
  int in = dark || number == kOwCastle ? OwFortRoomAt(f, sx, sy) : 0;
  bool lamps = dark;
  for (int i = 0; in > 0 && i < OwFortDefAt(f)->room[in - 1].count; i++) {  // The nearest lamp that burns.
    const OwFortPart *part = &OwFortDefAt(f)->parts[OwFortDefAt(f)->room[in - 1].first + i];
    if (part->kind == kFortBigBoo) {
      look->hall_height = (part->c - sy) * 16;
      continue;
    }
    int dx = (part->x - sx) * 16 + 8, dy = (part->y - sy) * 16 + 8;
    lamps |= part->kind == kFortLamp && part->channel != kFortTorch;
    if (part->kind != kFortLamp || !OwFortBurns(s, f, in, part) ||
        (look->light && dx * dx + dy * dy >= look->lamp_x * look->lamp_x + look->lamp_y * look->lamp_y))
      continue;
    look->light = 1, look->lamp_x = dx, look->lamp_y = dy;
  }
  if (!lamps || (in > 0 && (OwFortDone(s, f, in) || (OwStoryBossBeaten(number) && OwFortArenaGate(f, IntMin(in, OwFortDefAt(f)->rooms - 1))))))  // Ludwig's own two rooms once he is gone. Of the castle's rooms only one is dark.
    look->light = 2;
  if (number > 1 && !Open(f, sx, sy) && !(number == kOwCastle && OwReznorHole(sx, sy))) {
    look->art = kArtWall;
    look->state = Open(f, sx, sy - 1) | Open(f, sx, sy + 1) << 1 | Open(f, sx - 1, sy) << 2 | Open(f, sx + 1, sy) << 3;
    return true;
  }
  if (number == kOwCastle) {
    look->light = sx < 0 ? 3 : look->light;
    if (g_ow.story.pipe_x && (unsigned)(sx - kFortCastlePipe) < 2 && sy <= entry && sy > entry - kCastlePipeHigh) {
      look->art = kArtTravel, look->lift_x = (kFortCastlePipe - sx) * 16, look->lift_y = (entry + 1 - kCastlePipeHigh - sy) * 16;
      return true;
    }
    int hall = OwFortRoomAt(f, sx, sy);  // The gate in room 1, and doors like it where a section begins; the last one leads to the roof, and stays open once he is gone.
    const OwFortPart *gate = hall > 0 ? OwFortGateOf(f, hall) : NULL;
    if (gate && abs(sx - gate->x) < 4 && (unsigned)(gate->y - sy) < 8) {
      look->art = kArtGreat, look->row = hall > 1, look->lift_x = (gate->x - 3 - sx) * 16, look->lift_y = (gate->y - 7 - sy) * 16;
      look->state = g_ow.story.beaten, look->floor = OwFortGateTime();
      bool in = false;  // Someone is in there with Larry.
      for (int i = 0; i < kOwBossSlots; i++)
        in |= g_ow.bosses[i].kind == kOwBossLarry && g_ow.bosses[i].state != kBossCountdown && g_ow.bosses[i].state != kBossWipe;
      look->open = hall == OwFortDefAt(f)->rooms ? g_ow.story.bowser_beaten * 40 : g_ow.story.gate_open || in ? 40 : look->floor > kGateFalls ? IntMin(look->floor - kGateFalls, 40) : 0;
      return true;
    }
  }
  if (sx < 0) {  // The apron, with the door that opens from inside.
    look->outside = Cloudy(number);
    if (sx == -2 && (sy == entry || sy == entry - 1))
      look->art = kArtWayOut, look->row = sy != entry, look->state = !s->save[f].checkpoint;
    else if (number > 1 && sy == entry && ((sx == -7 && number != kOwCastle) || sx == -4))  // No stump shows the way to it.
      look->art = kArtLantern, look->state = 1;
    return true;
  }
  int room = OwFortRoomAt(f, sx, sy), level = OwFortLevel(s, f, room);
  const OwFortPart *p = OwFortPartAt(s, f, sx, sy, &push);
  if (number > 2)
    look->art = kArtRoom;  // Also where nothing is: the water, the clouds and the lifts are drawn here.
  for (int i = 0; (Cloudy(number) || number == 6 || number == kOwCastle) && room > 0 && i < OwFortDefAt(f)->room[room - 1].count; i++) {
    const OwFortPart *lift = &OwFortDefAt(f)->parts[OwFortDefAt(f)->room[room - 1].first + i];
    int left, top;
    if (lift->kind == kFortCrusher && sx >= lift->x - 1 && sx <= lift->x + 2 && sy >= lift->y - 1 && sy <= lift->b) {
      int act, bottom = OwFortCrusherAt(s, f, room, lift, &act);
      look->lift_x = (lift->x - sx) * 16, look->lift_y = bottom - 32 - sy * 16, look->press = act + 1, look->floor = (lift->b + 1 - sy) * 16;
    }
    if (lift->kind != kFortLift)
      continue;
    OwFortLiftAt(s, f, room, lift, &left, &top);
    if (left > sx * 16 - 48 && left < sx * 16 + 16 && top > sy * 16 - 16 && top < sy * 16 + 16)
      look->lift_x = left - sx * 16, look->lift_y = top - sy * 16;
  }
  int lava = OwFortLava(s, f, room, sx);
  if (lava != kFortDry) {
    const OwFortRoom *r = &OwFortDefAt(f)->room[room - 1];
    int left = OwFortLavaLeft(s, f, room);
    look->lava = lava - sy * 16, look->mark = (r->on - sy) * 16, look->next = (lava + 15) / 16 * 16 - 16 - sy * 16;
    look->heat = (left > 0) | (left > 0 && left < 32) << 1 | (sx == r->start) << 2;
    if (OwFortDone(s, f, room) || !r->rate)
      look->mark = 99, look->heat = 0;  // All over, or it never moves.
  }
  if (level != kFortDry) {
    const OwFortRoom *r = &OwFortDefAt(f)->room[room - 1];
    look->water = level - sy * 16;
    for (int i = r->first; i < r->first + r->count; i++) {
      const OwFortPart *raft = &OwFortDefAt(f)->parts[i];
      if (raft->kind != kFortRaft || (unsigned)(sx - raft->x) >= kFortRaftWide)
        continue;
      int top = OwFortRaftTop(s, f, room, raft), under;
      const OwFortPart *on = OwFortPartAt(s, f, sx, OwFortLevelRow(top) - 1, &under);
      look->raft = top - sy * 16, look->raft_x = sx - raft->x;
      look->crate = on && on->kind == kFortPush;  // It floats along.
      if (p == raft || (p && p == on && look->crate))
        return true;
    }
  }
  if (!p) {  // The top half of the way out: only for show.
    p = OwFortPartAt(s, f, sx, sy + 1, &push);
    if (p && p->kind == kFortExit)
      look->art = kArtWayOut, look->row = 1;
    else if (OwTileAt(x, y - g_ow.window_y0) == kMatCoin)
      look->art = kArtCoin;
    else if ((look->state = OwFortStalk(f, sx, sy)))
      look->art = kArtStalk;
    return true;
  }
  bool solid = OwTileAt(x, y - g_ow.window_y0) == kMatCastleStone, done = OwFortDone(s, f, room);
  const OwFortUse *u = OwFortUseOf(s, f, room);
  // A ghost lamp shows what a door or a portrait is, as a lamp of the room does. It is no light to the rules.
  bool shown = OwFortLit(s, f, room, p->x, p->y) || OwGhostLight((x - g_ow.window_x0) * 16 + 8, (y - g_ow.window_y0) * 16 + 8);
  look->row = p->kind != kFortPush && sy < p->y;
  look->state = !solid;
  switch (p->kind) {
  case kFortSwitch: look->art = kArtSwitch, look->state = done ? 2 : OwFortOn(s, f, room, p->channel);
    if (p->a)
      look->art = kArtValve;
    break;
  case kFortDoor: look->art = kArtDoor; break;
  case kFortLock: look->art = kArtLock; break;
  case kFortBlock: look->art = kArtBlock; break;
  case kFortTimed:
    look->art = kArtTimed;
    if (solid && !done && u && u->timer[p->channel] < kFortBlink && u->timer[p->channel] & 8)
      look->state = 1;
    break;
  case kFortBeat: {
    int left = OwFortBeatLeft(s, f, room, p);
    look->art = done && p->channel ? kArtRoom : kArtBeat, look->row = p->a != 240;  // A color for each period. An open hatch stays away.
    if (solid && !done && left < kFortBeatBlink && left & 4)
      look->state = 1;
    break;
  }
  case kFortLamp:
    look->art = kArtLamp, look->state = done || OwFortBurns(s, f, room, p);
    if (!done && p->channel != kFortTorch && look->state && u && u->timer[p->channel] < kFortBlink && u->timer[p->channel] & 8)
      look->state = 0;
    break;
  case kFortShy: look->art = kArtShy; break;
  case kFortGhost: look->art = kArtGhost; break;
  case kFortHatch: case kFortOrder:  // state: 0 dark, 1 real, 2 only paint. Order doors: 4 + candles, 8 more once they burn.
    look->art = kArtHatch;
    look->state = !shown ? 0 : p->c ? 1 : 2;
    if (p->kind == kFortOrder)
      look->state = 4 + p->c + (done || OwFortOn(s, f, room, p->c - 1) ? 8 : 0);
    else if (p->channel)  // One candle, for the torch it leads to.
      look->state = 5 + (s->save[f].locks >> (p->channel - 1) & 1 ? 8 : 0);
    break;
  case kFortPortrait: look->art = kArtPortrait, look->row = p->a, look->state = shown; break;
  case kFortPush: look->art = kArtCrate, look->state = 0; break;
  case kFortChest:
    look->art = kArtChest;
    look->state = p->a == kFortChestKey ? !OwFortKeyThere(s, f, room)
                : p->a == kFortChestReward ? (g_ow.story.rewards[OwZoneLocalPlayer()] & OwStoryReward(OwFortDefAt(f)->number)) != 0
                : s->save[f].chests[OwZoneLocalPlayer()] >> p->b & 1;
    break;
  case kFortLantern: look->art = kArtLantern, look->state = s->save[f].checkpoint == room; break;
  case kFortExit: look->art = kArtWayOut, look->state = 0; break;
  case kFortPipe: look->art = kArtPipe; break;
  case kFortNote: look->art = kArtNote; break;
  case kFortBell: look->art = kArtBell, look->state = OwFortRematch(f) == 1; break;
  case kFortGate: look->art = kArtGate; break;
  case kFortPlate: look->art = kArtPlate, look->state = OwFortOn(s, f, room, p->channel); break;
  case kFortCap:
    look->art = kArtCap, look->row = p->a, look->state = OwFortCapAwake(s, f, room, p);
    for (int i = 0; i < kOwPlayers && look->state == 1; i++) {  // Pressed down under the feet that touch it.
      const OwFortMan *m = &s->man[i];
      if (m->alive && m->fort == f + 1 && abs(m->x + 8 - (p->x - p->a + 1) * 16) < 20 && abs(m->y + 32 - p->y * 16) < 9)
        look->state = 3;
    }
    break;
  }
  return true;
}

// Only the renderer knows whether a worn lamp reveals a portrait or
// turns a painted doorway into bare wall.
bool OwFortBadgeVisible(int x, int y) {
  OwFortLook look;
  if (!OwFortLookAt(x, y, &look)) return false;
  if (look.art == kArtHatch) return look.state != 2;
  if (look.art == kArtPortrait) return look.state != 0;
  return look.art != kArtNone && look.art != kArtRoom;
}

static uint16_t Shape(OwFortLook look, int x, int y, uint32_t clock) {
  int u = x & 15, v = y & 15;
  bool edge = u == 0 || v == 0 || u == 15 || v == 15;
  char c = '.';
  switch (look.art) {
  case kArtSwitch: case kArtValve:
    c = look.art == kArtSwitch ? kSwitch[v][u] : kValve[look.state == 1][v][u];
    if (c == 'R' || c == 'r')  // Red waits for a hit, green is on, grey is spent.
      c = look.state == 2 ? (c == 'R' ? 's' : 'k') : look.state ? (c == 'R' ? 'G' : 'g') : c;
    break;
  case kArtDoor: case kArtGate:
    if (look.state)  // Raised: its feet show under the lintel.
      c = look.row ? (v < 5 ? kDoor[1][v][u] : v < 8 ? kDoor[0][v + 8][u] : '.') : '.';
    else
      c = kDoor[look.row][v][u];
    if (look.art == kArtGate)
      c = c == 'S' ? 'R' : c == 's' ? 'r' : c;  // The boss's gate is red.
    break;
  case kArtLock:
    c = !look.state ? kLock[look.row][v][u] : u < 2 || (look.row && v < 2) ? kLock[look.row][v][u] : '.';
    break;
  case kArtBlock:
    c = !look.state ? kBlock[v][u] : edge && (u + v) % 5 < 3 ? 'B' : '.';
    break;
  case kArtTimed:
    c = !look.state ? kTimed[v][u] : edge && (u + v) % 5 < 3 ? 'A' : '.';
    break;
  case kArtBeat:
    c = !look.state ? kBeat[v][u] : edge && (u + v) % 5 < 3 ? 'M' : '.';
    c = c == 'M' ? (look.row ? 'V' : 'G') : c == 'm' ? (look.row ? 'v' : 'g') : c;
    break;
  case kArtBean: return BeanPixel(look.state, x, y);
  case kArtCrate: c = kCrate[v][u]; break;
  case kArtChest: c = kChest[look.state][v][u]; break;
  case kArtLantern:
    c = kLantern[v][u];
    if (c == 'F' || c == 'L')
      c = !look.state ? 's' : c == 'L' ? 'L' : (clock / 8 + v) % 5 ? 'Y' : 'A';
    break;
  case kArtWayOut:
    c = kWayOut[look.row][v][u];
    if (look.state) {  // Dark, with two boards across.
      int down = (v + (look.row ? 0 : 16) - 9) * 15 / 21, a = abs(u - down), b = abs(15 - u - down), d = IntMin(a, b);
      c = down >= 0 && d < 3 ? d == 2 ? 'k' : a < 3 ? 'T' : 'O' : c == 'G' || c == 'g' || c == 'W' ? 'k' : c;
    }
    break;
  case kArtPipe: c = kPipe[v][u]; break;
  case kArtNote: c = kNote[v][u]; break;
  case kArtBell:
    c = kBell[v][u];
    if (!look.state) c = c == 'Y' || c == 'L' ? 'S' : c == 'y' ? 's' : c;  // It has rung today.
    break;
  case kArtLamp:
    c = kLamp[v][u];
    if (c == 'F' || c == 'L')
      c = !look.state ? (c == 'L' ? 'S' : 's') : c == 'L' ? 'W' : (clock / 6 + v) % 4 ? 'L' : 'Y';
    break;
  case kArtShy: c = !look.state ? kShy[v][u] : edge && (u + v) % 5 < 3 ? 'V' : '.'; break;
  case kArtGhost: c = !look.state ? kGhostBlock[v][u] : edge && (u + v) % 5 < 3 ? 'Y' : '.'; break;
  case kArtHatch:
    if (look.state == 2)
      return 0;  // Bare wall.
    c = kHatch[look.row][v][u];
    if (look.state > 4 && look.row && v >= 7 && v < 15) {  // Its candles, a burning one when its turn is over.
      int n = (look.state - 4) & 7, k = u - 8 + 2 * n;
      if (k >= 0 && k < 4 * n && (k & 3) < 3)
        c = v < 10 ? ((k & 3) != 1 ? c : look.state > 12 ? (v == 7 ? 'A' : 'L') : v == 9 ? 'k' : c) : (k & 3) == 2 ? 'S' : 'W';
    }
    if (c == 'q' || c == 'Q')
      c = look.state == 1 ? (c == 'Q' ? 'Y' : 'y') : c == 'Q' ? 'v' : 'k';
    break;
  case kArtPortrait:  // The one that is a switch has a silver frame, and looks at whoever brings light.
    c = kPortrait[v][u];
    c = c == 'e' ? (look.row && look.state ? 'R' : 'k') : c == 'Q' ? (look.row ? 'W' : 'Y') : c == 'q' ? (look.row ? 'S' : 'y') : c;
    break;
  case kArtGreat: return GreatPixel(look, u - look.lift_x, v - look.lift_y, clock);
  case kArtTravel: return TravelPixel(u - look.lift_x, v - look.lift_y - look.state);
  case kArtPlate: return PlatePixel(u, v, look.state);
  case kArtCap: return OwCapPixel(look.row * 16 + u, v, look.state, look.state == 3 ? 3 : 0);
  case kArtStalk: return StalkPixel(look.state == 1 ? u - 16 : u, y);
  case kArtCoin: return CoinPixel(u, v, clock);
  case kArtWall: return look.number == kOwCastle ? (Bright(look, x, y) ? CastlePixel(look.state, x, y) : Dim(CastlePixel(look.state, x, y))) : look.number == 7 ? CitadelPixel(look.state, x, y) : look.number == 6 ? RuinPixel(look.state, x, y) : OwIsHouse(look.number) ? (Bright(look, x, y) ? HouseWallPixel(look.state, x, y) : Dim(HouseWallPixel(look.state, x, y))) : look.number == 5 ? (Bright(look, x, y) ? ManorPixel(look.state, x, y) : Dim(ManorPixel(look.state, x, y))) : Cloudy(look.number) ? CloudBrickPixel(look.state, x, y) : look.number == kOwWreck ? HouseWallPixel(look.state, x, y) : look.number == 3 ? CrystalPixel(look.state, x, y) : WallPixel(look.state, x, y);
  }
  return Color(c);
}

uint16_t OwFortPixel(OwFortLook look, int x, int y, uint32_t clock) {
  uint16_t c = Shape(look, x, y, clock);
  int v = (y & 15) - look.raft;
  if (!c && v >= 0 && v < 16)
    c = RaftPixel(look.raft_x * 16 + (x & 15), v);
  if (look.lift_y < 16 && (Cloudy(look.number) || look.number == kOwCastle) && !look.outside && look.art != kArtWall && look.art != kArtGreat && look.art != kArtTravel) {  // In front of all that is in the room.
    int lx = (x & 15) - look.lift_x, ly = (y & 15) - look.lift_y;
    uint16_t cloud = (unsigned)lx < 48 && (unsigned)ly < 16 ? LiftPixel(lx, ly) : 0;
    c = cloud ? cloud : c;
  }
  if (look.press) {
    uint16_t press = PressPixel(look, x, y, clock);
    c = press ? press : c;
  }
  if (!c && look.crate && v < 0 && v >= -16)
    c = Color(kCrate[v + 16][x & 15]);
  if (c && (look.number == 7 || look.number == kOwCastle) && look.lava != kFortDry && look.art != kArtWall)
    return Lava(look, x, y, clock, c, false);
  return !c ? OwFortBackdrop(look, x, y, clock) : (look.number == 3 || look.number == kOwWreck || look.number == kOwCastle) && look.art != kArtWall ? Water(look, x, y, clock, c) : c;
}
