// Ground families (ticket 058). See ow_family.h and spikes/S7-biome-gfx.md, "Proposed layout".
#include "ow_family.h"

#include <stddef.h>

static const OwFamilyDef kFamilies[kOwFamilyCount] = {
  {0x000, 0x180, 2},  // Grassland: the stock pieces, tiles and row.
  {0x200, 0x1C0, 3},  // Cave.
  {0x300, 0x1E0, 1},  // Castle stone (owner, 2026-12-21).
};

const OwFamilyDef *OwFamily(int f) {
  return f >= 0 && f < kOwFamilyCount ? &kFamilies[f] : NULL;
}

bool OwFamilyIsGround(uint16_t m) {
  return m == 0x03F || m == 0x100 || (m >= 0x145 && m <= 0x14F);
}

uint16_t OwFamilyMap16(int f, uint16_t piece) {
  if (f <= 0 || f >= kOwFamilyCount || !OwFamilyIsGround(piece))
    return piece;
  return kFamilies[f].page | (piece & 0xFF);
}

bool OwFamilyPiece(uint16_t m, int *f, uint16_t *piece) {
  for (int i = 1; i < kOwFamilyCount; i++) {
    if ((m & 0xFF00) != kFamilies[i].page)
      continue;
    uint16_t p = (m & 0xFF) == 0x3F ? 0x03F : 0x100 | (m & 0xFF);
    if (!OwFamilyIsGround(p))
      return false;
    *f = i;
    *piece = p;
    return true;
  }
  return false;
}

void OwFamilyWords(int f, const uint16_t base[4], uint16_t out[4]) {
  const OwFamilyDef *d = OwFamily(f);
  for (int i = 0; i < 4; i++) {
    uint16_t t = base[i], tile = t & 0x3FF;
    if (d && f > 0 && tile >= 0x180 && tile < 0x1A0)  // Core pieces only; slopes (0x1A0+) wait for ticket 063.
      t = (uint16_t)((t & 0xE000) | (uint16_t)d->row << 10 | (d->tile_base + (tile - 0x180)));
    out[i] = t;
  }
}
