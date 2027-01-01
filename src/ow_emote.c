#include "ow_emote.h"
#include <stdlib.h>

const char *const kOwEmoteNames[kOwEmotes + 1] = {"", "HI", "YES", "NO", "LAUGH", "ANGRY", "HEART", "HELP", "LOOK"};

static const char *const kArt[kOwEmotes][kEmoteHigh] = {
  {"..k.k.k....", ".kykykyk...", ".kykykyk.k.", ".kykykykkyk", ".kyyyyykyyk", ".kyyyyyyyk.", ".kyyyyyyk..", "..kyyyyk...", "...kkkk...."},
  {"...........", ".........gg", "........ggg", "gg.....ggg.", "ggg...ggg..", ".ggg.ggg...", "..ggggg....", "...ggg.....", "....g......"},
  {".rr.....rr.", ".rrr...rrr.", "..rrr.rrr..", "...rrrrr...", "....rrr....", "...rrrrr...", "..rrr.rrr..", ".rrr...rrr.", ".rr.....rr."},
  {"..kkkkkkk..", ".kyyyyyyyk.", "kyykyyykyyk", "kykykykykyk", "kyyyyyyyyyk", "kykkkkkkkyk", "kyykrrrkyyk", ".kyykkkyyk.", "..kkkkkkk.."},
  {"..kkkkkkk..", ".krrrrrrrk.", "krkrrrrrkrk", "krrkrrrkrrk", "krrkrrrkrrk", "krrrrrrrrrk", "krrkkkkkrrk", ".krkrrrkrk.", "..kkkkkkk.."},
  {"...........", "..rr...rr..", ".rrrr.rrrr.", ".rwrrrrrrr.", ".rrrrrrrrr.", "..rrrrrrr..", "...rrrrr...", "....rrr....", ".....r....."},
  {"...........", "...........", "rrr.rrr.rrr", "r...r.r.r..", "rrr.r.r.rrr", "..r.r.r...r", "rrr.rrr.rrr", "...........", "..........."},
  {"....bbb....", "....bbb....", "....bbb....", "....bbb....", ".bbbbbbbbb.", "..bbbbbbb..", "...bbbbb...", "....bbb....", ".....b....."},
};
static const int8_t kRing[kOwEmotes][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

static int Same(const char *a, const char *b) {
  while (*a && (*a >= 'a' && *a <= 'z' ? *a - 32 : *a) == *b) a++, b++;
  return !*a && !*b;
}

int OwEmoteNamed(const char *name) {
  static const struct { const char *name; int emote; } kMore[] = {
    {"WAVE", 1}, {"HELLO", 1}, {"HAHA", 4}, {"LOL", 4}, {"LOVE", 6}, {"SOS", 7}, {"HELP!", 7}, {"HERE", 8}, {"LOOK HERE", 8},
  };
  if (name[0] >= '1' && name[0] <= '0' + kOwEmotes && !name[1]) return name[0] - '0';
  for (int i = 1; i <= kOwEmotes; i++)
    if (Same(name, kOwEmoteNames[i])) return i;
  for (unsigned i = 0; i < sizeof(kMore) / sizeof(kMore[0]); i++)
    if (Same(name, kMore[i].name)) return kMore[i].emote;
  return 0;
}

uint32_t OwEmotePixel(int emote, int x, int y) {
  switch (kArt[emote - 1][y][x]) {
  case 'k': return 0xff211928;
  case 'y': return 0xffffcc3b;
  case 'r': return 0xffe83c48;
  case 'g': return 0xff2ca048;
  case 'b': return 0xff3878e0;
  case 'w': return 0xffffffff;
  }
  return 0;
}

int OwEmoteToward(int x, int y) {
  if (abs(x) < 16000 && abs(y) < 16000) return 0;
  int right = 2 * abs(x) < abs(y) ? 0 : x < 0 ? -1 : 1, down = 2 * abs(y) < abs(x) ? 0 : y < 0 ? -1 : 1;
  for (int i = 0; i < kOwEmotes; i++)
    if (kRing[i][0] == right && kRing[i][1] == down) return i + 1;
  return 0;
}

void OwEmoteAt(int emote, int *right, int *down) { *right = kRing[emote - 1][0], *down = kRing[emote - 1][1]; }
