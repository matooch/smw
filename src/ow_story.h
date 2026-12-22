#ifndef OW_STORY_H
#define OW_STORY_H

#include <stdint.h>
#include <stdbool.h>

enum { kOwKeyCount = 7, kOwAllKeys = (1 << kOwKeyCount) - 1 };

// Bit n-1 describes stronghold n. Neither bit = unfound, found only =
// discovered, both = boss beaten. ST3 shares awards even with later joiners.
typedef struct OwStory {
  uint8_t found, beaten, castle_open;
  uint8_t keys[4];  // Global players, independent of zone slot assignments.
} OwStory;

static inline uint8_t OwStoryBit(int n) {
  return n >= 1 && n <= kOwKeyCount ? 1u << (n - 1) : 0;
}

#endif
