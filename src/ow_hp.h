#ifndef OW_HP_H
#define OW_HP_H

// Open-world per-player HP (ticket 025). Pure: no game headers, unit-tested in tests/ow_hp_test.c.
// Each player has HP (max kOwMaxHp, shown later as 10 hearts) and armor. Nothing calls the
// damage rule yet; ticket 026 hooks it into the game.
#include <stdint.h>
#include <stdbool.h>

enum { kOwMaxHp = 20, kOwStartHp = 10, kOwHitDamage = 4 };

// All uint8, no padding: saved and hashed as raw bytes.
typedef struct OwHp {
  uint8_t hp;     // Current HP, 0-OwHpMax.
  uint8_t armor;  // Armor subtracted from every hit.
  uint8_t max, pad;  // Ticket 216: this player's hearts * 2. 0 is a new player.
} OwHp;

static inline int OwHpMax(const OwHp *h) { return h->max ? h->max : kOwStartHp; }

// Applies `damage` after armor, at least 1. Returns true if this hit took hp to 0.
// hp never goes below 0.
bool OwHpDamage(OwHp *h, int damage);
// Ticket 217: one heart more, and full. False at 10 hearts.
bool OwHpGrow(OwHp *h);
// Restores hp to the player's maximum (armor untouched).
void OwHpFill(OwHp *h);
// Ticket 213: how much a fall of `pixels` hurts. Below 192 (12 tiles) nothing; from 192
// on 2, and 2 more for every further 64.
int OwFallDamage(int pixels);
// Ticket 266: one frame with the head under water or not. True when it hurts: after 20 seconds, 40 with a reed mask, and every second from then on.
enum { kBreath = 1200, kBreathMask = 2400, kDrownDamage = 2 };
bool OwBreathStep(uint16_t *breath, bool under, bool mask);

#endif