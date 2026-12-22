#ifndef OW_VILLAGER_H
#define OW_VILLAGER_H
#include "ow_npc.h"
#include "../assets/art/villagers.inc"

typedef struct {
  unsigned design, skin, cloth;
} OwVillagerLook;

static inline OwVillagerLook OwVillagerAppearance(const OwTown *town, int i) {
  const OwNpc *a = &town->actors[i];
  unsigned style = a->who % 6;
  // Only slot four repeats a role. Keep the first trader's look stable.
  if (i == kNpcRoles && style == town->actors[0].who % 6)
    style = (style + 1) % 6;
  return (OwVillagerLook){6 * a->role + style, (a->who / 6) % 5, (a->who / 30) % 8};
}

static inline uint32_t OwVillagerColor(OwVillagerLook look, unsigned index) {
  if (index < 7) return kVillagerBase[0][index];
  if (index < 9) return kVillagerHair[look.design % 6][index - 7];
  if (index < 12) return kVillagerSkin[look.skin][index - 9];
  return kVillagerCloth[look.cloth][index - 12];
}
#endif
