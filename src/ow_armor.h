#ifndef OW_ARMOR_H
#define OW_ARMOR_H

// Helm and vest on the player (ticket 173), only a picture. The helm is the hat itself: the pixels the player's own graphics draw
// it with, in the colors of the metal, so it fits every pose. Pure, unit-tested in tests/ow_armor_test.c.
#include <stdbool.h>
#include <stdint.h>

enum { kArmorSize = 64, kArmorTiers = 5 };  // Copper, iron, silver, gold, nova.
enum { kArmorMario, kArmorToad, kArmorToadette };  // How the head is drawn; Luigi's is Mario's.

typedef struct OwArmorPic {
  uint8_t extra, pose;  // Accessory ID and player pose for front/back views.
  bool right;
  uint8_t ink[kArmorSize][kArmorSize];   // In: the player's color numbers, 0 where he is not.
  uint32_t rgb[kArmorSize][kArmorSize];  // Out: 0xff...... where armor covers him, else 0.
} OwArmorPic;

// tint: the color the player chose, mixed into the metal's darker shades, or 0.
// helm, vest: 1 to kArmorTiers, 0 for none. colors: his 16 colors, as 0xRRGGBB.
void OwArmorDress(OwArmorPic *pic, int head, bool big, int helm, int vest, const uint32_t colors[16], uint32_t tint);

#endif
