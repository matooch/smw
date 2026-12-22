#ifndef OW_STORY_H
#define OW_STORY_H

#include <stdint.h>
#include <stdbool.h>

enum { kOwKeyCount = 7, kOwAllKeys = (1 << kOwKeyCount) - 1, kOwAllRewards = (1 << (kOwKeyCount + 2)) - 1 };

// Bit n-1 describes stronghold n. Neither bit = unfound, found only =
// discovered, both = boss beaten. ST3 shares awards even with later joiners.
typedef struct OwStory {
  uint8_t found, beaten, castle_open;
  uint8_t keys[4];  // Global players, independent of zone slot assignments.
  uint8_t gate_open, bowser_beaten;  // The guardian of Bowser's gate is beaten; so is Bowser.
  uint8_t pad;
  uint16_t minis;       // A bit per beaten mini-boss.
  uint16_t rewards[4];  // Per player, a bit per boss reward taken: strongholds 1-7, the gate, Bowser.
} OwStory;

static inline uint8_t OwStoryBit(int n) {
  return n >= 1 && n <= kOwKeyCount ? 1u << (n - 1) : 0;
}

#endif
