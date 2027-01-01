#ifndef OW_PLANTS_H
#define OW_PLANTS_H

#include "ow_gen2.h"

// Species are derived, never serialized. Only the three existing foliage anchors
// enter the level table. Paired designs are consecutive.
typedef enum OwPlant {
  kWildTuft0, kWildTuft1, kWildBerry0, kWildBerry1, kWildSnow, kWildFern0, kWildFern1,
  kWildDry, kWildThorn, kWildBare, kWildStump, kWildVine, kWildTrail, kWildPaleVine,
  kWildIvy, kWildKelp, kWildRoots, kWildWeb, kWildMoss0, kWildMoss1, kWildBloom,
  kWildAir, kWildMoon, kWildFire, kWildBed, kWildRoot, kWildGrain0, kWildGrain1,
  kWildGlow0, kWildGlow1, kWildBounce, kWildPuff, kWildShell, kWildPaleFern, kWildBush,
  kWildMushroom, kWildFlower, kWildIceFlower,  // Ticket 278: power-ups, only in worlds with kOwTroves. Drawn as the ripe crops.
  kWildCount
} OwPlant;

OwPlant OwPlantAt(uint64_t seed, int x, int y, int tile);
int OwPlantDrop(OwPlant plant);
void OwCavePlants(uint64_t seed, int x0, int y0, uint8_t out[kOwChunk][kOwChunk]);
int OwFieldPlant(uint64_t seed, int x, int tile);

#endif
