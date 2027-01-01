#ifndef OW_LOOK_H
#define OW_LOOK_H

// Ticket 264: how a player looks, by their own choice: a character and a color. One byte, 0 for "never chose". Pure,
// unit-tested in tests/ow_look_test.c.
#include <stdint.h>
#include <stdbool.h>

enum { kLookCharacters = 4, kLookColors = 12, kLooks = kLookCharacters * kLookColors };  // Mario, Luigi, Toad, Toadette; color 0 is their own.
enum { kExtraNone, kExtraStraw, kExtraTop, kExtraBeanie, kExtraCrown, kExtraGlasses, kExtraShades, kExtraPack, kExtras };
extern const char *const kExtraNames[kExtras];
extern const char *const kLookCharacterNames[kLookCharacters], *const kLookColorNames[kLookColors];

static inline uint8_t OwLookMake(int character, int color) { return 1 + character * kLookColors + color; }
static inline int OwLookCharacter(uint8_t look) { return look ? (look - 1) / kLookColors : 0; }
static inline int OwLookColor(uint8_t look) { return look ? (look - 1) % kLookColors : 0; }

uint32_t OwLookRgb(int color);  // 0xRRGGBB, or 0 for their own colors.
// Colors 6-15 of a player's palette (BGR555) with their clothes in another color. Skin, eyes and the cape's yellow stay.
void OwLookRecolor(uint16_t out[10], const uint16_t from[10], int character, bool fire, int color);

#endif
