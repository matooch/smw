#ifndef OW_THROW_H
#define OW_THROW_H

#include <stdbool.h>
#include <stdint.h>
#include "ow_items.h"

// World pixels survive window shifts. X arithmetic wraps modulo 2^32.
typedef struct OwFlight {
  uint32_t x;
  int32_t y;
  uint16_t hits;
  int8_t dir;  // Zero when inactive.
  uint8_t age;
} OwFlight;

typedef struct OwThrows {
  OwFlight hammer, boomerang, stone;
  uint16_t cooldown, pending;
  uint16_t sling, pad;  // Frames until the slingshot is ready.
} OwThrows;

enum { kSlingCooldown = 30, kStoneAge = 27, kHammerCooldown = 120, kTurnAge = 24, kOwThrowMeant = 1 << 15 };  // In hits and pending: thrown with Down held, so it may hit villagers (160).

// Differences of successive heights t*(t-24)/4 give a symmetric 36px arc.
static inline void OwHammerStep(OwFlight *f) {
  int t = ++f->age;
  f->x += 3 * f->dir;
  f->y += t * (t - 24) / 4 - (t - 1) * (t - 25) / 4;
}

// Straight for 10 tiles. True at the end, before the slingshot is ready again.
static inline bool OwStoneStep(OwFlight *f) {
  f->x += 6 * f->dir;
  return ++f->age >= kStoneAge;
}

static inline int OwReturnStep(int d) {
  return d < -6 ? -6 : d > 6 ? 6 : d;
}

// True on catch. Reset the damage mask before the first inbound step.
static inline bool OwBoomerangStep(OwFlight *f, uint32_t x, int y) {
  if (f->age < kTurnAge) {
    f->x += 4 * f->dir;
    f->age++;
    return false;
  }
  if (f->age == kTurnAge) {
    f->hits &= kOwThrowMeant;
    f->age++;
  }
  f->x += OwReturnStep((int32_t)(x - f->x));
  f->y += OwReturnStep(y - f->y);
  int32_t dx = (int32_t)(x - f->x), dy = y - f->y;
  return dx >= -10 && dx <= 10 && dy >= -12 && dy <= 12;
}

#endif
