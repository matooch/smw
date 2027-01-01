// Open-world per-player HP (ticket 025). Pure; see ow_hp.h.
#include "ow_hp.h"

bool OwHpDamage(OwHp *h, int damage) {
  if (!h->hp)
    return true;  // Already at 0: the hit changes nothing.
  int eff = damage - h->armor;  // Armor first, then at least 1.
  if (eff < 1)
    eff = 1;
  h->hp = h->hp > eff ? h->hp - eff : 0;  // Never below 0.
  return h->hp == 0;
}

void OwHpFill(OwHp *h) {
  h->max = (uint8_t)OwHpMax(h);
  h->hp = h->max;
}

bool OwHpGrow(OwHp *h) {
  if (OwHpMax(h) >= kOwMaxHp) return false;
  h->max = (uint8_t)(OwHpMax(h) + 2);
  OwHpFill(h);
  return true;
}

int OwFallDamage(int pixels) {
  if (pixels < 192)
    return 0;
  return 2 + 2 * ((pixels - 192) / 64);
}

bool OwBreathStep(uint16_t *breath, bool under, bool mask) {
  int limit = mask ? kBreathMask : kBreath;
  if (!under) *breath = 0;
  else if (++*breath >= limit + 60) *breath = limit;
  else return *breath == limit;
  return under;
}
