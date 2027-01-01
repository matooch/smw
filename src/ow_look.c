#include "ow_look.h"

const char *const kExtraNames[kExtras] = {"NONE", "STRAW HAT", "TOP HAT", "BEANIE", "CROWN", "GLASSES", "SHADES", "BACKPACK"};
const char *const kLookCharacterNames[kLookCharacters] = {"Mario", "Luigi", "Toad", "Toadette"};
const char *const kLookColorNames[kLookColors] = {"Original", "Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink", "Brown", "White", "Black"};
static const uint8_t kRgb[kLookColors][3] = {
  {0}, {31, 3, 5}, {31, 15, 1}, {31, 26, 3}, {5, 25, 5}, {2, 24, 23}, {5, 12, 31}, {19, 6, 30}, {31, 12, 23}, {19, 11, 5}, {30, 30, 31}, {9, 9, 12},
};

// The colors their clothes are drawn in, bit 0 for color 6. With the fire flower the game turns other ones red.
#define C(n) (1 << (n - 6))
static const uint16_t kClothes[kLookCharacters][2] = {
  {C(8) | C(9) | C(13), C(10) | C(11) | C(12)}, {C(8) | C(9) | C(13), C(10) | C(11) | C(12)},
  {C(6) | C(7) | C(11) | C(13), C(7) | C(11) | C(13) | C(14) | C(15)},
  {C(6) | C(7) | C(8) | C(11) | C(13), C(6) | C(7) | C(8) | C(9) | C(11) | C(13)},
};
#undef C

static int Max3(int a, int b, int c) { return a > b ? a > c ? a : c : b > c ? b : c; }
static int Min3(int a, int b, int c) { return -Max3(-a, -b, -c); }

uint32_t OwLookRgb(int color) {
  const uint8_t *k = kRgb[color];
  return color ? (uint32_t)k[0] * 255 / 31 << 16 | (uint32_t)k[1] * 255 / 31 << 8 | k[2] * 255 / 31 : 0;
}

void OwLookRecolor(uint16_t out[10], const uint16_t from[10], int character, bool fire, int color) {
  for (int i = 0; i < 10; i++) {
    int r = from[i] & 31, g = from[i] >> 5 & 31, b = from[i] >> 10 & 31, light = Max3(r, g, b), low = Min3(r, g, b);
    out[i] = from[i];
    if (!color || !light || !(kClothes[character][fire] >> i & 1)) continue;
    int c[3];  // As light as before, and as pale.
    for (int k = 0; k < 3; k++) c[k] = (kRgb[color][k] * (light - low) + 31 * low) / 31;
    out[i] = c[0] | c[1] << 5 | c[2] << 10;
  }
}
