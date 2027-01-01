#ifndef OW_STORY_H
#define OW_STORY_H

#include "ow_players.h"
#include "ow_clock.h"
#include <stdint.h>
#include <stdbool.h>

enum { kOwCastle = 8, kOwBowser = 9 };  // Where a stronghold's number goes: Bowser's castle, whose boss is Larry, his prize the open gate; and Bowser himself.
enum { kOwHouse = 10, kOwHouses = 5, kOwLookout = 15, kOwNest = 16, kOwWreck = 17, kOwSides = 3 };  // Tickets 088a, 244, 245: the numbers of the ghost houses are 10 to 14. They are no strongholds: no key, and nobody has to. Nor are the side strongholds from 15 on (tickets 272, 279).
// The bits of OwStory.minis. A house has one for its beaten Big Boo, and one for being found.
// A side stronghold has the same two, the pairs one after the other: OwStorySide.
enum { kOwMiniCaptain = 1 << 11, kOwMiniLookout = 1 << 12, kOwMiniReznor = 1, kOwMiniBigBoo = 1 << 1, kOwMiniHouse = kOwMiniBigBoo << 5 };  // Five bits of "beaten", so that a fifth house moves nothing.
enum { kOwKeyTalkDays = 3, kOwKeyCount = 7, kOwAllKeys = (1 << kOwKeyCount) - 1 };

// Bit n-1 describes stronghold n. Neither bit = unfound, found only =
// discovered, both = boss beaten. ST3 shares awards even with later joiners.
typedef struct OwStory {
  uint8_t found, beaten, castle_open;
  uint8_t keys[kOwPlayers];  // Global players, independent of zone slot assignments.
  uint8_t gate_open, bowser_beaten;  // The guardian of Bowser's gate is beaten; so is Bowser.
  uint8_t last_key;     // For the banner of a key: its number; kOwCastle for the gate.
  uint8_t pad[2];
  uint32_t minis;       // A bit per beaten mini-boss, and per ghost house or side stronghold that was found.
  uint32_t rewards[kOwPlayers];  // Per player, a bit per boss reward taken: strongholds 1-7, the gate, Bowser, the ghost houses, the side strongholds.
  uint32_t key_clock;   // World clock + 1 when the last key was won, 0 = none yet. People talk about it for three days.
  int32_t pipe_x;       // Left column of the travel pipe beside the first village, 0 = not risen yet.
  uint32_t light_day[kOwPlayers];  // Per player: the day + 1 on which a last light saved them last.
  uint32_t home_at[kOwPlayers];    // Per player: world clock + 1 when the ending set them down in the first village. Not saved.
  uint32_t won_day[kOwKeyCount + 1];  // Ticket 269: the day + 1 on which strongholds 1-7 last lost a rematch; [0]: Bowser's last defeat, the first one too.
} OwStory;

enum { kOwBowserDays = 7 };  // Ticket 273: so long after each defeat he is back on his roof.

static inline uint8_t OwStoryBit(int n) {
  return n >= 1 && n <= kOwKeyCount ? 1u << (n - 1) : 0;
}

static inline bool OwIsHouse(int n) { return n >= kOwHouse && n < kOwHouse + kOwHouses; }
static inline bool OwIsSide(int n) { return n >= kOwLookout && n < kOwLookout + kOwSides; }
// A side stronghold's bit in OwStory.minis: bit = kOwMiniCaptain for beaten, kOwMiniLookout for found.
static inline uint32_t OwStorySide(int n, uint32_t bit) { return bit << 2 * (n - kOwLookout); }
// Whose rewards anyone may have: what is beaten, as bits of OwStory.rewards.
static inline uint32_t OwStoryWon(uint8_t beaten, bool gate, bool bowser, uint32_t minis) {
  uint32_t won = beaten | gate << 7 | bowser << 8 | (minis / kOwMiniBigBoo & ((1 << kOwHouses) - 1)) << (kOwHouse - 1);
  for (int n = kOwLookout; n < kOwLookout + kOwSides; n++)
    if (minis & OwStorySide(n, kOwMiniCaptain)) won |= 1u << (n - 1);
  return won;
}

// The bit in OwStory.rewards: strongholds 1-7, the gate, Bowser, the ghost houses.
static inline uint32_t OwStoryReward(int n) {
  return n >= 1 && n < kOwLookout + kOwSides ? 1u << (n - 1) : 0;
}

static inline uint32_t OwStoryToday(uint32_t clock) { return clock / kOwDayFrames + 1; }  // Day + 1.

// The guide knows planned strongholds too. Zero means the great gate.
static inline int OwStoryNextFort(uint8_t beaten) {
  for (int n = 1; n <= kOwKeyCount; n++)
    if (!(beaten & OwStoryBit(n))) return n;
  return 0;
}

#endif
