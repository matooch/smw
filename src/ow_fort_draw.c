// Looks of the stronghold parts and fixtures (ticket 082). Original pixel art, one shape and one color per meaning:
// a round button is a switch, steel bars are a door, gold with a keyhole needs the key, a blue block follows a switch,
// an orange one runs out, a wooden crate can be pushed, a wheel is a valve. A dotted outline is a block that is not there now.
// Stronghold 2 (ticket 086a) has walls and a backdrop of its own, and mushroom caps: pink ones bounce, grey ones sleep.
// Stronghold 3 (ticket 086b) has blue walls, and water and a raft drawn to the pixel, between the rows they count in.
#include "ow_fort_draw.h"
#include "ow_mode.h"
#include "ow_level.h"
#include "ow_fort.h"
#include "ow_pocket_draw.h"
#include "ow_rng.h"
#include "ow_zones.h"
#include "util.h"

enum { kArtNone, kArtSwitch, kArtDoor, kArtLock, kArtBlock, kArtTimed, kArtCrate, kArtChest, kArtLantern, kArtWayOut, kArtPipe, kArtGate,
       kArtCap, kArtStalk, kArtCoin, kArtWall, kArtValve, kArtRoom };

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

// ---- Stronghold 2.

// Pixel (x, y) of a cap, 32 x 16. `dip`: rows it is pressed down.
static uint16_t CapPixel(int x, int y, bool awake, int dip) {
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

uint16_t OwFortBackdrop(OwFortLook look, int x, int y, uint32_t clock) {
  if (look.number == 3)
    return Water(look, x, y, clock, SunkenBackdrop(x, y));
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
  return OwFortRoomAt(f, sx, sy) == 0 && OwFortTile(&g_ow.forts, f, sx, sy) != kMatCastleStone;
}

bool OwFortLookAt(int x, int y, OwFortLook *look) {
  *look = (OwFortLook){0};
  int sx, sy, push = 0, f = OwFortAt(g_ow.seed, x, y, &sx, &sy) - 1;
  if (f < 0)
    return false;
  const OwForts *s = &g_ow.forts;
  int number = OwFortDefAt(f)->number, entry = OwFortDefAt(f)->entry;
  look->number = number;
  look->water = look->raft = kFortDry;
  if (number > 1 && !Open(f, sx, sy)) {
    look->art = kArtWall;
    look->state = Open(f, sx, sy - 1) | Open(f, sx, sy + 1) << 1 | Open(f, sx - 1, sy) << 2 | Open(f, sx + 1, sy) << 3;
    return true;
  }
  if (sx < 0) {  // The apron, with the door that opens from inside.
    if (sx == -2 && (sy == entry || sy == entry - 1))
      look->art = kArtWayOut, look->row = sy != entry, look->state = !s->save[f].checkpoint;
    else if (number > 1 && sy == entry && (sx == -7 || sx == -4))  // No stump shows the way to it.
      look->art = kArtLantern, look->state = 1;
    return true;
  }
  int room = OwFortRoomAt(f, sx, sy), level = OwFortLevel(s, f, room);
  const OwFortPart *p = OwFortPartAt(s, f, sx, sy, &push);
  if (number == 3)
    look->art = kArtRoom;  // Also where nothing is: the water is drawn here.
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
  case kFortCap:
    look->art = kArtCap, look->row = p->a, look->state = OwFortCapAwake(s, f, room, p);
    for (int i = 0; i < 4 && look->state == 1; i++) {  // Pressed down under the feet that touch it.
      const OwFortMan *m = &s->man[i];
      if (m->alive && m->fort == f + 1 && abs(m->x + 8 - (p->x - p->a + 1) * 16) < 20 && abs(m->y + 32 - p->y * 16) < 9)
        look->state = 3;
    }
    break;
  }
  return true;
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
  case kArtCap: return CapPixel(look.row * 16 + u, v, look.state, look.state == 3 ? 3 : 0);
  case kArtStalk: return StalkPixel(look.state == 1 ? u - 16 : u, y);
  case kArtCoin: return CoinPixel(u, v, clock);
  case kArtWall: return look.number == 3 ? CrystalPixel(look.state, x, y) : WallPixel(look.state, x, y);
  }
  return Color(c);
}

uint16_t OwFortPixel(OwFortLook look, int x, int y, uint32_t clock) {
  uint16_t c = Shape(look, x, y, clock);
  int v = (y & 15) - look.raft;
  if (!c && v >= 0 && v < 16)
    c = RaftPixel(look.raft_x * 16 + (x & 15), v);
  if (!c && look.crate && v < 0 && v >= -16)
    c = Color(kCrate[v + 16][x & 15]);
  return !c ? OwFortBackdrop(look, x, y, clock) : look.number == 3 && look.art != kArtWall ? Water(look, x, y, clock, c) : c;
}
