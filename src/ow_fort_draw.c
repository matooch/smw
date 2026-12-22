// Looks of the stronghold parts and fixtures (ticket 082). Original pixel art, one shape and one color per meaning:
// a round button is a switch, steel bars are a door, gold with a keyhole needs the key, a blue block follows a switch,
// an orange one runs out, a wooden crate can be pushed. A dotted outline is a block that is not there now.
#include "ow_fort_draw.h"
#include "ow_mode.h"
#include "ow_level.h"
#include "ow_fort.h"
#include "ow_zones.h"
#include "util.h"

enum { kArtNone, kArtSwitch, kArtDoor, kArtLock, kArtBlock, kArtTimed, kArtCrate, kArtChest, kArtLantern, kArtWayOut, kArtPipe, kArtGate };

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
  default: return 0;
  }
}

static const char *const kSwitch[16] = {  // R, r: the button.
  "kkkkkkkkkkkkkkkk", "kSSSSSSSSSSSSSSk", "kSsssssssssssssk", "kSssskkkkkkssssk",
  "kSsskRRRRRRksssk", "kSskRRWWRRRRkssk", "kSkRRWWRRRRRRksk", "kSkRRWRRRRRRRksk",
  "kSkRRRRRRRRRRksk", "kSkRRRRRRRRRrksk", "kSkrRRRRRRRrrksk", "kSskrRRRRRrrkssk",
  "kSsskrrrrrrksssk", "kSssskkkkkkssssk", "kSsssssssssssssk", "kkkkkkkkkkkkkkkk",
};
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
static const char *const kCrate[16] = {
  "oooooooooooooooo", "oTTTTTTTTTTTTTTo", "oToooooooooooOTo", "oTooTTooooTTooTo",
  "oToTTTOooOTTToTo", "oToTTTTOOTTTToTo", "oTooOTTTTTTOooTo", "oToooOTTTTOoooTo",
  "oToooOTTTTOoooTo", "oTooOTTTTTTOooTo", "oToTTTTOOTTTToTo", "oToTTTOooOTTToTo",
  "oTooTTooooTTooTo", "oTOoooooooooooTo", "oTTTTTTTTTTTTTTo", "oooooooooooooooo",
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

bool OwFortLookAt(int x, int y, OwFortLook *look) {
  *look = (OwFortLook){0};
  int sx, sy, push = 0, f = OwFortAt(g_ow.seed, x, y, &sx, &sy) - 1;
  if (f < 0)
    return false;
  const OwForts *s = &g_ow.forts;
  if (sx < 0) {  // The apron, with the door that opens from inside.
    if (sx == -2 && (sy == OwFortDefAt(f)->entry || sy == OwFortDefAt(f)->entry - 1))
      *look = (OwFortLook){kArtWayOut, sy != OwFortDefAt(f)->entry, !s->save[f].checkpoint};
    return true;
  }
  const OwFortPart *p = OwFortPartAt(s, f, sx, sy, &push);
  if (!p) {  // The top half of the way out: only for show.
    p = OwFortPartAt(s, f, sx, sy + 1, &push);
    if (p && p->kind == kFortExit)
      *look = (OwFortLook){kArtWayOut, 1, 0};
    return true;
  }
  int room = OwFortRoomAt(f, sx, sy);
  bool solid = OwTileAt(x, y - g_ow.window_y0) == kMatCastleStone, done = OwFortDone(s, f, room);
  const OwFortUse *u = OwFortUseOf(s, f, room);
  look->row = p->kind != kFortPush && sy < p->y;
  look->state = !solid;
  switch (p->kind) {
  case kFortSwitch: look->art = kArtSwitch, look->state = done ? 2 : OwFortOn(s, f, room, p->channel); break;
  case kFortDoor: look->art = kArtDoor; break;
  case kFortLock: look->art = kArtLock; break;
  case kFortBlock: look->art = kArtBlock; break;
  case kFortTimed:
    look->art = kArtTimed;
    if (solid && !done && u && u->timer[p->channel] < kFortBlink && u->timer[p->channel] & 8)
      look->state = 1;
    break;
  case kFortPush: look->art = kArtCrate, look->state = 0; break;
  case kFortChest:
    look->art = kArtChest;
    look->state = p->a == kFortChestKey ? !OwFortKeyThere(s, f, room)
                : p->a == kFortChestReward ? (g_ow.story.rewards[OwZoneLocalPlayer()] & OwStoryBit(OwFortDefAt(f)->number)) != 0
                : s->save[f].chests[OwZoneLocalPlayer()] >> p->b & 1;
    break;
  case kFortLantern: look->art = kArtLantern, look->state = s->save[f].checkpoint == room; break;
  case kFortExit: look->art = kArtWayOut, look->state = 0; break;
  case kFortPipe: look->art = kArtPipe; break;
  case kFortGate: look->art = kArtGate; break;
  }
  return true;
}

uint16_t OwFortPixel(OwFortLook look, int u, int v, uint32_t clock) {
  bool edge = u == 0 || v == 0 || u == 15 || v == 15;
  char c = '.';
  switch (look.art) {
  case kArtSwitch:
    c = kSwitch[v][u];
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
  }
  return Color(c);
}
